"""Verify exact exported ELF identity; synthetic files contain no game data."""
import importlib.util
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(root / "dm/shared"))
import overlay_contract

script = root / "dm/android/tools/verify_prebuilt_overlay.py"
spec = importlib.util.spec_from_file_location("verify_prebuilt_overlay", script)
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)


def elf(fingerprint):
    data = bytearray(0x400)
    data[:6] = b"\x7fELF\x02\x01"
    struct.pack_into("<HH", data, 16, 3, 183)
    struct.pack_into("<QQ", data, 32, 64, 0x300)
    struct.pack_into("<HHHH", data, 54, 56, 1, 64, 4)
    struct.pack_into("<IIQQQQQQ", data, 64, 1, 4, 0x100, 0x1000, 0x1000, 65, 65, 4096)
    data[0x100:0x141] = fingerprint.encode("ascii") + b"\0"
    names = b"\0dm_overlay_identity_v1\0"
    data[0x180:0x180 + len(names)] = names
    struct.pack_into("<IBBHQQ", data, 0x1c0 + 24, 1, 0x11, 0, 1, 0x1000, 65)
    struct.pack_into("<IIQQQQIIQQ", data, 0x300 + 64, 0, 1, 2, 0x1000, 0x100, 65, 0, 0, 1, 0)
    struct.pack_into("<IIQQQQIIQQ", data, 0x300 + 128, 0, 3, 0, 0, 0x180, len(names), 0, 0, 1, 0)
    struct.pack_into("<IIQQQQIIQQ", data, 0x300 + 192, 0, 11, 0, 0, 0x1c0, 48, 2, 1, 8, 24)
    return data


expected = overlay_contract.source_fingerprint(root)
data = elf(expected)
assert module.identity(data) == expected
for offset, replacement in ((0x181, b"x"), (0x100, b"g"), (64 + 4, b"\x06")):
    damaged = bytearray(data)
    damaged[offset:offset + len(replacement)] = replacement
    try:
        module.identity(damaged)
        raise AssertionError("invalid native identity accepted")
    except ValueError:
        pass
try:
    module.identity(data[:100])
    raise AssertionError("truncated ELF accepted")
except ValueError:
    pass
with tempfile.TemporaryDirectory(prefix="dm-prebuilt-identity-") as temp:
    lib = Path(temp) / "libdm.so"
    lib.write_bytes(data)
    subprocess.run([sys.executable, str(script), "--library", str(lib)], check=True)
    lib.write_bytes(elf("a" * 64))
    result = subprocess.run([sys.executable, str(script), "--library", str(lib)], capture_output=True)
    assert result.returncode != 0 and b"differs from current sources" in result.stderr
print("PASS embedded native identity, mismatched and malformed prebuilts")
