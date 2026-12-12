#!/usr/bin/env python3
"""Assemble and validate the device tools directory that the Android build packages (-PdmToolsDir).

    assemble_tools.py --output DIR --native DIR --runtime DIR [--query-spv DIR]
    assemble_tools.py --check DIR

Layout of DIR:  jniLibs/arm64-v8a/*.so   (helper executables named lib*.so, libraries, the Python runtime)
                assets/                  (stdlib.zip, site-packages.zip, extra-packages.zip, mappings.json, query-spv.zip)
                tools.manifest           (SHA-256 and size of every file)

--native is the output of build_native.sh; --runtime holds the prepared third-party runtime in the same layout
(jniLibs/arm64-v8a + assets): CPython, NumPy, Pillow, lz4, Capstone, the Android build of hactool, the shader translator
and OpenSSL. Every .so must be 64-bit ARM and 16 KiB aligned (required for devices with 16 KiB pages).
"""
import argparse
import hashlib
import io
import re
from pathlib import Path
import shutil
import struct
import sys
import zipfile

REQUIRED_LIBS = (
    "libpython_exec.so", "libpython3.14.so", "libhactool_exec.so", "libdmsh_xlate_exec.so", "libtranslator.so",
    "libcrypto.so", "libssl.so", "libspirv_opt_exec.so", "libspirv_val_exec.so", "libdeswizzle.so",
    "libcapstone.so", "lib_lz4_block.so", "lib_lz4_version.so",
)
REQUIRED_ASSETS = ("stdlib.zip", "site-packages.zip", "mappings.json", "query-spv.zip")
QUERY_NAMES = ("q_val0", "q_val8", "q_dlt0", "q_dlt8")
EM_AARCH64 = 183
PT_LOAD = 1
PAGE = 0x4000
LIBS = Path("jniLibs/arm64-v8a")
ASSETS = Path("assets")


def check_elf(path):
    """Return a list of problems: 64-bit little-endian AArch64, 16 KiB aligned loadable segments."""
    data = path.read_bytes()
    if len(data) < 64 or data[:4] != b"\x7fELF":
        return ["not an ELF file"]
    if data[4] != 2 or data[5] != 1:
        return ["not a 64-bit little-endian ELF"]
    machine = struct.unpack_from("<H", data, 18)[0]
    problems = []
    if machine != EM_AARCH64:
        problems.append("not AArch64 (e_machine %d)" % machine)
    phoff, = struct.unpack_from("<Q", data, 32)
    phentsize, phnum = struct.unpack_from("<HH", data, 54)
    loads = 0
    for i in range(phnum):
        p_type, _flags, offset, vaddr, _paddr, _filesz, _memsz, align = struct.unpack_from("<IIQQQQQQ", data, phoff + i * phentsize)
        if p_type != PT_LOAD:
            continue
        loads += 1
        if align % PAGE:
            problems.append("segment %d alignment %#x is not a multiple of 16 KiB" % (i, align))
        elif offset % align != vaddr % align:
            problems.append("segment %d offset and address are not congruent" % i)
    if not loads:
        problems.append("no loadable segments")
    return problems


PATH_STRING = re.compile(rb"/Users/[^\x00]*")
TEXT_PATH = re.compile(rb"/Users/[^\s'\"<>:\x00]*")


def _blank(match):
    return b"/build" + b"_" * (len(match.group()) - 6)


def scrub_build_paths(data):
    """Replace embedded developer-machine paths in a binary (assert strings, rpaths, linker paths: NUL-terminated).

    Length is kept so every offset stays valid; the strings are diagnostic only. Prebuilt third-party libraries
    should eventually be rebuilt with -ffile-prefix-map instead; the manifest records the scrubbed bytes."""
    return PATH_STRING.sub(_blank, data)


def scrub_text_paths(data):
    """The same for source text (a path inside a string literal): stops at quotes, whitespace and separators."""
    return TEXT_PATH.sub(_blank, data)


def copy_library(source, target):
    data = source.read_bytes()
    clean = scrub_build_paths(data)
    target.write_bytes(clean)
    shutil.copymode(source, target)
    return clean != data


def copy_zip(source, target):
    """Copy a zip asset with embedded developer paths scrubbed from every member (fresh CRCs; modules only record them as file names)."""
    with zipfile.ZipFile(source) as src, zipfile.ZipFile(target, "w", zipfile.ZIP_DEFLATED) as dst:
        for info in src.infolist():
            data = src.read(info)
            dst.writestr(info.filename if info.is_dir() else zipfile.ZipInfo(info.filename, info.date_time), scrub_text_paths(data),
                         compress_type=zipfile.ZIP_DEFLATED)


def sha256(path):
    h = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1 << 20), b""):
            h.update(block)
    return h.hexdigest()


def manifest_lines(root):
    lines = []
    for path in sorted(root.rglob("*")):
        if path.is_file() and path.name != "tools.manifest":
            lines.append("%s\t%d\t%s" % (path.relative_to(root).as_posix(), path.stat().st_size, sha256(path)))
    return lines


def query_zip(folder):
    """Zip the precompiled query kernels (pack_builtin_queries.py --write-prebuilt output) with their source hash."""
    folder = Path(folder)
    names = [n + ".spv" for n in QUERY_NAMES] + ["source.sha256"]
    missing = [n for n in names if not (folder / n).is_file()]
    if missing:
        raise ValueError("query kernels are missing: %s" % missing)
    buffer = io.BytesIO()
    with zipfile.ZipFile(buffer, "w", zipfile.ZIP_DEFLATED) as archive:
        for n in names:
            archive.write(folder / n, n)
    return buffer.getvalue()


def check(root):
    """Validate a tools directory; returns a list of problems (empty = fine)."""
    root = Path(root)
    problems = []
    for name in REQUIRED_LIBS:
        if not (root / LIBS / name).is_file():
            problems.append("missing library %s" % name)
    for name in REQUIRED_ASSETS:
        if not (root / ASSETS / name).is_file():
            problems.append("missing asset %s" % name)
    for path in sorted((root / LIBS).glob("*.so")) if (root / LIBS).is_dir() else []:
        problems += ["%s: %s" % (path.name, p) for p in check_elf(path)]
    recorded = root / "tools.manifest"
    if not recorded.is_file():
        problems.append("tools.manifest is missing")
    elif recorded.read_text(encoding="utf-8").splitlines() != manifest_lines(root):
        problems.append("tools.manifest does not match the files")
    return problems


def assemble(output, native, runtime, query_spv):
    output = Path(output)
    if output.exists():
        raise ValueError("output already exists: %s" % output)
    (output / LIBS).mkdir(parents=True)
    (output / ASSETS).mkdir(parents=True)
    for source in sorted(Path(runtime, LIBS).glob("*.so")):
        copy_library(source, output / LIBS / source.name)
    for source in sorted(Path(native).glob("lib*.so")):
        copy_library(source, output / LIBS / source.name)
    for source in sorted(Path(runtime, ASSETS).glob("*")):
        if source.suffix == ".zip":
            copy_zip(source, output / ASSETS / source.name)
        elif source.is_file():
            shutil.copy2(source, output / ASSETS / source.name)
    (output / ASSETS / "query-spv.zip").write_bytes(query_zip(query_spv))
    (output / "tools.manifest").write_text("\n".join(manifest_lines(output)) + "\n", encoding="utf-8")
    return check(output)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--check", type=Path)
    parser.add_argument("--output", type=Path)
    parser.add_argument("--native", type=Path)
    parser.add_argument("--runtime", type=Path)
    parser.add_argument("--query-spv", type=Path)
    args = parser.parse_args(argv)
    try:
        if args.check:
            problems = check(args.check)
        else:
            if not (args.output and args.native and args.runtime and args.query_spv):
                parser.error("--output, --native, --runtime and --query-spv are required")
            problems = assemble(args.output, args.native, args.runtime, args.query_spv)
    except (OSError, ValueError) as error:
        print("assemble_tools: %s" % error, file=sys.stderr)
        return 1
    for problem in problems:
        print("PROBLEM: %s" % problem, file=sys.stderr)
    if not problems:
        print("device tools OK")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
