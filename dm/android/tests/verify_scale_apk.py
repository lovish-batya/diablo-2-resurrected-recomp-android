#!/usr/bin/env python3
"""Inspect a LOCAL APK only; never installs or accesses Android."""
import argparse
from pathlib import Path
import re
import subprocess
import tempfile
import zipfile

p = argparse.ArgumentParser()
p.add_argument("apk", type=Path)
p.add_argument("--aapt2", required=True)
p.add_argument("--aapt", help="Android build-tools aapt (default: sibling of --aapt2)")
p.add_argument("--nm", required=True, help="NDK llvm-nm")
p.add_argument("--enabled", choices=("yes", "no"), required=True)
args = p.parse_args()
enabled = args.enabled == "yes"
manifest = subprocess.check_output(
    [args.aapt2, "dump", "xmltree", "--file", "AndroidManifest.xml", str(args.apk)], text=True)
application = manifest.split("E: application", 1)[1].split("E: activity", 1)[0]
label = re.search(r"android:label\(0x[0-9a-f]+\)=([^\n]+)", application)
assert label, "missing merged application label"
if enabled:
    assert '"D2R Mobile (PoC)"' in label.group(1), "wrong probe manifest label"
else:
    assert label.group(1).startswith("@0x"), "ordinary manifest label is not a resource"
aapt = args.aapt or str(Path(args.aapt2).with_name("aapt"))
badging = subprocess.check_output([aapt, "dump", "badging", str(args.apk)], text=True)
labels = re.findall(r"(?m)^application-label(?:-[^:]+)?:'([^']*)'$", badging)
expected = "D2R Mobile (PoC)" if enabled else "D2R Mobile"
assert labels and all(value == expected for value in labels), ("unexpected launcher labels", labels)
controls = ("DebugScalePrepareActivity", "DebugScaleActivity")
for name in controls:
    blocks = re.split(r"(?m)^\s+E: activity ", manifest)
    matches = [b for b in blocks[1:] if f'com.lovish.d2rmobile.{name}"' in b]
    assert len(matches) == (1 if enabled else 0), (name, "manifest presence")
    if enabled:
        assert '="android.permission.DUMP"' in matches[0], (name, "permission")
        assert re.search(r"android:exported[^=\n]*=true", matches[0]), (name, "exported")
        assert "E: intent-filter" not in matches[0], (name, "unexpected filter")
with zipfile.ZipFile(args.apk) as z:
    assert not [n for n in z.namelist() if n.startswith("assets/") or
                n.endswith((".patched.bin", ".xgs", "derived.tsv"))], "unexpected game/assets paths"
    dex = b"".join(z.read(n) for n in z.namelist() if re.fullmatch(r"classes\d*\.dex", n))
    for name in controls:
        assert ((f"Lcom/lovish/d2rmobile/{name};".encode() in dex) == enabled), (name, "dex presence")
    lib = z.read("lib/arm64-v8a/libdm.so")
    with tempfile.TemporaryDirectory(prefix="dm-scale-apk-check-") as out:
        path = Path(out) / "libdm.so"
        path.write_bytes(lib)
        symbols = subprocess.check_output([args.nm, "-D", "--defined-only", str(path)], text=True)
    assert ("Java_com_lovish_d2rmobile_DebugScaleActivity_nativeArm" in symbols) == enabled
    assert "Java_com_lovish_d2rmobile_DmActivity_nativeStart" in symbols
    assert b"/Users/" not in lib, "unexpected host path in native library"
print(f"PASS APK inspection: enabled={enabled}; launcher label, manifest, dex, JNI symbols, packaging")
