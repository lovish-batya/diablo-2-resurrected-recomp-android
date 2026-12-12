#!/usr/bin/env python3
"""On-device extraction: runs the project's extractor on the player's packages and keys.

    device_extract.py --keys KEYS [--title-keys FILE] --output DIR --workspace DIR PACKAGE...

The hactool executable comes from DM_HACTOOL. Progress and failures are single machine-readable lines
(DMSTAGE / DMERROR); no key material is ever printed.
"""
import argparse
import os
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "tools"))
import extract_game  # noqa: E402


def main(argv=None):
    parser = argparse.ArgumentParser()
    parser.add_argument("--keys", type=Path, required=True)
    parser.add_argument("--title-keys", type=Path)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--workspace", type=Path, required=True)
    parser.add_argument("packages", nargs="+", type=Path)
    args = parser.parse_args(argv)
    hactool = os.environ.get("DM_HACTOOL")
    if not hactool or not os.access(hactool, os.X_OK):
        print("DMERROR\tThe extraction tool is missing from this build.", flush=True)
        return 2
    print("DMSTAGE\textract", flush=True)
    try:
        extract_game.extract(args.packages, args.keys, args.output, args.workspace, hactool,
                             title_keys=args.title_keys, use_default_title_keys=False)
    except (ValueError, FileExistsError) as error:
        # extract_game writes these messages for the player and never includes key values
        print("DMERROR\t%s" % error, flush=True)
        return 2
    except RuntimeError as error:
        print("DMERROR\t%s" % error, flush=True)
        return 1
    except Exception as error:
        print("DMERROR\tExtraction failed (%s)." % type(error).__name__, flush=True)
        return 1
    print("DMSTAGE\textract-done", flush=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
