#!/usr/bin/env python3
"""在隔离工作区构建安卓调试壳 APK。 | Build a debug Android shell APK in an isolated workspace."""

import argparse
import io
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import zipfile


REPO = Path(__file__).resolve().parents[3]
GENERATED = (
    "host/dm_vault_tab.h", "host/dm_hud_exp.h",
    "host/dm_bright_levels.inc",
)
PRIVATE_ANNOTATIONS = frozenset((
    "dm/tools/annot/comments.tsv", "dm/tools/annot/oldnames.tsv",
))


def run(args, *, cwd=None, stdout=None, env=None):
    subprocess.run(args, cwd=cwd, stdout=stdout, env=env, check=True)


RELEASE_DN = "CN=D2R Mobile, O=D2R Mobile"
RELEASE_KEYS = ("DM_ANDROID_KEYSTORE", "DM_ANDROID_KEY_ALIAS", "DM_ANDROID_KEY_PASS")


def read_release_env(path):
    """Release signing settings from KEY=VALUE lines (default ~/.config/dm-android/release.env); the key never goes into the repository."""
    values = {}
    for line in Path(path).read_text(encoding="utf-8").splitlines():
        line = line.strip()
        if not line or line.startswith("#") or "=" not in line:
            continue
        key, value = line.split("=", 1)
        values[key.strip().removeprefix("export ").strip()] = value.strip().strip("'\"")
    missing = [key for key in RELEASE_KEYS if not values.get(key)]
    if missing:
        raise ValueError("Incomplete release signing settings in %s: %s" % (path, ", ".join(missing)))
    if not Path(values["DM_ANDROID_KEYSTORE"]).is_file():
        raise ValueError("Release keystore not found: " + values["DM_ANDROID_KEYSTORE"])
    return {key: values[key] for key in RELEASE_KEYS}


def build_tool(name):
    sdk = os.environ.get("ANDROID_HOME") or os.environ.get("ANDROID_SDK_ROOT")
    if not sdk:
        raise ValueError("Set ANDROID_HOME to verify a release APK")
    versions = sorted((p for p in (Path(sdk) / "build-tools").iterdir() if (p / name).is_file()),
                      key=lambda p: [int(x) if x.isdigit() else 0 for x in p.name.split(".")])
    if not versions:
        raise ValueError("Android build-tools %s not found under %s" % (name, sdk))
    return str(versions[-1] / name)


def verify_release_apk(apk, settings):
    """The APK must carry the release key (same certificate as the keystore, project subject) and must not be debuggable."""
    env = dict(os.environ, DM_ANDROID_KEY_PASS=settings["DM_ANDROID_KEY_PASS"])
    certs = subprocess.run([build_tool("apksigner"), "verify", "--print-certs", str(apk)],
                           capture_output=True, text=True, check=True).stdout
    digest = next((line.split(": ", 1)[1].strip() for line in certs.splitlines() if "certificate SHA-256 digest" in line), "")
    subject = next((line.split(": ", 1)[1].strip() for line in certs.splitlines() if "certificate DN" in line), "")
    keytool = Path(os.environ.get("JAVA_HOME", "")) / "bin" / "keytool"
    listing = subprocess.run([str(keytool) if keytool.is_file() else "keytool", "-list", "-v", "-keystore", settings["DM_ANDROID_KEYSTORE"],
                              "-storepass:env", "DM_ANDROID_KEY_PASS", "-alias", settings["DM_ANDROID_KEY_ALIAS"]],
                             capture_output=True, text=True, check=True, env=env).stdout
    wanted = next((line.split("SHA256:", 1)[1].strip().replace(":", "").lower() for line in listing.splitlines() if "SHA256:" in line), "")
    if not digest or digest.lower() != wanted:
        raise ValueError("Release APK is not signed with the release key")
    if subject != RELEASE_DN:
        raise ValueError("Unexpected release certificate subject: " + subject)
    badging = subprocess.run([build_tool("aapt"), "dump", "badging", str(apk)], capture_output=True, text=True, check=True).stdout
    if "application-debuggable" in badging:
        raise ValueError("Release APK is debuggable")
    return digest


def copy_source(repo, dest):
    result = subprocess.run(
        ["git", "-C", str(repo), "ls-files", "-z", "-co", "--exclude-standard", "--", "dm"],
        stdout=subprocess.PIPE, check=True,
    )
    for raw in set(result.stdout.split(b"\0")) - {b""}:
        relative = Path(os.fsdecode(raw))
        if relative.is_absolute() or ".." in relative.parts or relative.parts[0] != "dm":
            raise ValueError("Unexpected path in git file list: " + str(relative))
        if relative.as_posix() in PRIVATE_ANNOTATIONS:
            raise ValueError("Private annotation table must not be tracked: " + str(relative))
        source = repo / relative
        if not source.exists() and not source.is_symlink():
            continue
        target = dest / relative
        target.parent.mkdir(parents=True, exist_ok=True)
        if source.is_symlink():
            raise ValueError("Source symlinks are not supported: " + str(relative))
        shutil.copy2(source, target)
    for relative in GENERATED:
        if (dest / "dm" / relative).exists():
            raise ValueError("Generated file would shadow a shell stub: " + relative)


DEVICE_ASSETS = frozenset(("assets/" + n for n in (
    "stdlib.zip", "site-packages.zip", "extra-packages.zip", "mappings.json", "dm-src.zip", "query-spv.zip")))
GAME_SUFFIXES = (".xgs", ".patched.bin", ".data", "derived.tsv")


def check_apk(apk, derived, repo):
    with zipfile.ZipFile(apk) as archive:
        names = archive.namelist()
        forbidden = [n for n in names if n.endswith(GAME_SUFFIXES)
                     or (n.startswith("assets/") and n not in DEVICE_ASSETS) or "overlay" in n]
        if forbidden:
            raise ValueError("Unexpected game content in APK: " + ", ".join(forbidden[:3]))
        for nested in sorted(DEVICE_ASSETS & set(names)):
            if not nested.endswith(".zip"):
                continue
            try:
                with zipfile.ZipFile(io.BytesIO(archive.read(nested))) as inner:
                    inside = [n for n in inner.namelist() if n.endswith(GAME_SUFFIXES) or "overlay_variants" in n.split("/")]
            except zipfile.BadZipFile:
                raise ValueError("%s is not a valid archive" % nested)
            if inside:
                raise ValueError("Unexpected game content in %s: %s" % (nested, ", ".join(inside[:3])))
        library = archive.read("lib/arm64-v8a/libdm.so")
        home = str(Path.home()).encode()
        for name in names:
            if name.endswith("/"):
                continue
            data = archive.read(name)
            if home in data or b"/Users/" in data:
                raise ValueError("APK contains a local path in " + name)

    candidates = set()
    for line in derived.read_text(encoding="utf-8").splitlines():
        fields = line.split("\t")
        if fields[0] == "VTROW" and len(fields) >= 9:
            candidates.update(s for s in fields[7:9] if len(s) >= 6)
    checked = 0
    for value in sorted(candidates):
        found = subprocess.run(
            ["git", "-C", str(repo), "grep", "-q", "-F", "--", value, "--", "."],
            stdout=subprocess.DEVNULL, stderr=subprocess.PIPE,
        )
        if found.returncode not in (0, 1):
            raise RuntimeError("git grep failed while checking the APK")
        if found.returncode == 0:
            continue
        checked += 1
        if value.encode("utf-8") in library:
            raise ValueError("APK native library contains game-derived table data")
    if checked < 100:
        raise ValueError("Not enough game-derived strings to verify the APK: %d" % checked)


def build(repo, romfs, workspace, gradle, offline=False, application_id=None, tools_dir=None, release=None):
    if sys.version_info < (3, 10):
        raise ValueError("Android shell build requires Python 3.10 or later")
    if not (romfs / "data" / "build_manifest.psv").is_file():
        raise ValueError("Missing game resource manifest in " + str(romfs))
    workspace.mkdir(parents=True, exist_ok=True)
    run_dir = Path(tempfile.mkdtemp(prefix="android-shell-", dir=workspace))
    tree = run_dir / "tree"
    gen = run_dir / "gen"
    ref = run_dir / "ref"
    gen.mkdir()
    ref.mkdir()
    print("Build workspace:", run_dir, flush=True)
    copy_source(repo, tree)
    scripts = (
        (repo / "dm" / "tools" / "gen_vault_table.py", "dm_vault_tab.h"),
        (repo / "dm" / "tools" / "gen_hud_exp.py", "dm_hud_exp.h"),
        (repo / "dm" / "tools" / "gen_bright_levels.py", "dm_bright_levels.inc"),
    )
    for script, output in scripts:
        with (gen / output).open("wb") as stream:
            run([sys.executable, str(script), str(romfs)], stdout=stream)
    run([sys.executable, str(repo / "dm" / "tools" / "native_art" / "generate.py"), str(romfs),
         "--output-dir", str(ref / "native_art")])
    shutil.copy2(ref / "native_art" / "dm_touch_native_art.c", gen)
    for name in ("dm_vault_tab.h", "dm_hud_exp.h", "dm_touch_native_art.c"):
        shutil.copy2(gen / name, ref)
    stubs = repo / "dm" / "tools" / "shell_stubs.py"
    run([sys.executable, str(stubs), "data-gen", str(gen), str(ref / "derived.tsv")])
    run([sys.executable, str(stubs), "stubs-gen", str(gen)])
    command = [gradle, "--no-daemon"]
    if offline:
        command.append("--offline")
    extra = ["-PdmAppId=" + application_id] if application_id else []
    if tools_dir:
        extra.append("-PdmToolsDir=" + str(tools_dir))
    kind = "release" if release else "debug"
    environment = dict(os.environ, **release) if release else None
    if not release:
        environment = {key: value for key, value in os.environ.items() if key != "DM_ANDROID_KEYSTORE"}
    run(command + ["-p", str(tree / "dm" / "android"), ":app:assemble" + kind.capitalize(),
                   "-PdmGenDir=" + str(gen), "-PdmPython=" + sys.executable] + extra, env=environment)
    apk = tree / "dm" / "android" / "app" / "build" / "outputs" / "apk" / kind / ("app-%s.apk" % kind)
    check_apk(apk, ref / "derived.tsv", repo)
    if release:
        print("Release certificate SHA-256:", verify_release_apk(apk, release), flush=True)
    result = run_dir / ("D2RMobile-android.apk" if release else "D2RMobile-android-debug.apk")
    shutil.copy2(apk, result)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("romfs", type=Path, help="user-owned extracted RomFS directory")
    parser.add_argument("workspace", type=Path, help="directory for an isolated build")
    parser.add_argument("--gradle", default=shutil.which("gradle"), help="Gradle executable")
    parser.add_argument("--offline", action="store_true", help="do not download Gradle dependencies")
    parser.add_argument("--application-id", help="install under another application id (side-by-side test build)")
    parser.add_argument("--tools-dir", type=Path, help="device tools directory to package (see dm/android/device/assemble_tools.py)")
    parser.add_argument("--release", action="store_true",
                        help="build the signed release APK; signing settings come from --signing-env")
    parser.add_argument("--signing-env", type=Path,
                        default=Path(os.environ.get("DM_ANDROID_SIGN") or Path.home() / ".config" / "dm-android" / "release.env"),
                        help="file with DM_ANDROID_KEYSTORE / DM_ANDROID_KEY_ALIAS / DM_ANDROID_KEY_PASS (never in the repository)")
    args = parser.parse_args()
    if not args.gradle:
        parser.error("Gradle was not found; supply --gradle")
    try:
        release = read_release_env(args.signing_env) if args.release else None
        result = build(REPO, args.romfs.resolve(), args.workspace.resolve(), args.gradle, args.offline,
                       args.application_id, args.tools_dir.resolve() if args.tools_dir else None, release)
    except (OSError, ValueError, RuntimeError, subprocess.CalledProcessError, zipfile.BadZipFile, KeyError) as error:
        print("Android shell build failed:", error, file=sys.stderr)
        return 1
    print("Release APK:" if args.release else "Debug APK:", result)
    return 0


if __name__ == "__main__":
    sys.exit(main())
