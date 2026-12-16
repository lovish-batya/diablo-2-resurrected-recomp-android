#!/usr/bin/env python3
"""Verify the exported overlay identity in a trusted prebuilt Android ELF."""
import argparse
from pathlib import Path
import struct
import sys

root = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(root / "dm/shared"))
import overlay_contract


def identity(data: bytes) -> str:
    def unpack(fmt, offset):
        size = struct.calcsize(fmt)
        if offset < 0 or offset + size > len(data):
            raise ValueError("truncated ELF")
        return struct.unpack_from(fmt, data, offset)

    def section_bytes(section):
        offset, size = section[4], section[5]
        if offset > len(data) or size > len(data) - offset:
            raise ValueError("truncated ELF section")
        return data[offset:offset + size]

    if len(data) < 64 or data[:6] != b"\x7fELF\x02\x01":
        raise ValueError("expected little-endian ELF64")
    if unpack("<HH", 16) != (3, 183):
        raise ValueError("expected an arm64 shared library")
    phoff = unpack("<Q", 32)[0]
    phentsize, phnum = unpack("<HH", 54)
    if phentsize != 56 or not phnum or phoff + phentsize * phnum > len(data):
        raise ValueError("missing or malformed ELF segments")
    segments = [unpack("<IIQQQQQQ", phoff + i * phentsize) for i in range(phnum)]
    shoff = unpack("<Q", 40)[0]
    shentsize, shnum = unpack("<HH", 58)
    if shentsize != 64 or not shnum or shoff + shentsize * shnum > len(data):
        raise ValueError("missing or malformed ELF sections")
    sections = [unpack("<IIQQQQIIQQ", shoff + i * shentsize) for i in range(shnum)]
    found = []
    for section in sections:
        if section[1] != 11:  # SHT_DYNSYM
            continue
        link, entsize = section[6], section[9]
        if link >= shnum or sections[link][1] != 3 or entsize != 24:
            raise ValueError("malformed dynamic symbols")
        strings, symbols = section_bytes(sections[link]), section_bytes(section)
        if len(symbols) % entsize:
            raise ValueError("malformed dynamic symbol table")
        for offset in range(0, len(symbols), entsize):
            name, info, other, index, value, size = struct.unpack_from("<IBBHQQ", symbols, offset)
            if name >= len(strings):
                raise ValueError("invalid dynamic symbol name")
            end = strings.find(b"\0", name)
            if end < 0:
                raise ValueError("unterminated dynamic symbol name")
            if strings[name:end] != b"dm_overlay_identity_v1":
                continue
            if info != 0x11 or other & 3 or not 0 < index < shnum or size != 65:
                raise ValueError("invalid overlay identity symbol")
            payload = sections[index]
            if payload[1] != 1 or not payload[2] & 2 or payload[2] & 1:
                raise ValueError("overlay identity is not read-only allocated data")
            raw = section_bytes(payload)
            relative = value - payload[3]
            if relative < 0 or relative + size > len(raw):
                raise ValueError("overlay identity outside its section")
            file_offset = payload[4] + relative
            if not any(p[0] == 1 and p[1] & 4 and not p[1] & 2
                       and value >= p[3] and value + size <= p[3] + p[5]
                       and file_offset == p[2] + value - p[3]
                       for p in segments):
                raise ValueError("overlay identity is not in a read-only load segment")
            value_bytes = raw[relative:relative + size]
            if value_bytes[-1:] != b"\0":
                raise ValueError("unterminated overlay identity")
            try:
                value_text = value_bytes[:-1].decode("ascii")
            except UnicodeDecodeError as error:
                raise ValueError("invalid overlay identity") from error
            if len(value_text) != 64 or any(c not in "0123456789abcdef" for c in value_text):
                raise ValueError("invalid overlay identity")
            found.append(value_text)
    if len(found) != 1:
        raise ValueError("prebuilt library lacks one exported dm_overlay_identity_v1 symbol")
    return found[0]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--library", type=Path, required=True)
    parser.add_argument("--variant", choices=("standard", "fsr-testprobe", "dropdown-diagnostic"),
                        default="standard")
    args = parser.parse_args()
    try:
        actual = identity(args.library.read_bytes())
        expected = overlay_contract.source_fingerprint(root, args.variant)
        if actual != expected:
            raise ValueError("prebuilt native overlay identity differs from current sources")
    except (OSError, ValueError, overlay_contract.ContractError) as error:
        raise SystemExit("prebuilt overlay verification failed: " + str(error))
    print("Prebuilt native overlay identity verified")


if __name__ == "__main__":
    main()
