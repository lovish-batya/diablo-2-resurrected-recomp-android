#!/usr/bin/env python3
"""Generate Java constants from the same overlay contract used by CMake."""
import argparse
import sys
from pathlib import Path

root = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(root / "dm/shared"))
import overlay_contract


def generate(output: Path) -> None:
    values = {v: overlay_contract.source_fingerprint(root, v)
              for v in ("standard", "fsr-testprobe", "dropdown-diagnostic")}
    source = """// Generated from dm/shared/overlay_contract.py; do not edit.
package com.lovish.d2rmobile;

final class OverlayIdentity {
    private OverlayIdentity() {}
    static String expected(String variant) {
        switch (variant) {
%s
            default: throw new IllegalArgumentException("unknown overlay variant");
        }
    }
}
""" % "\n".join(f'            case "{name}": return "{value}";'
                for name, value in values.items())
    output.parent.mkdir(parents=True, exist_ok=True)
    with output.open("w", encoding="utf-8", newline="\n") as stream:
        stream.write(source)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    generate(parser.parse_args().output)
