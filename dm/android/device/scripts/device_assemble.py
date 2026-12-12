#!/usr/bin/env python3
"""On-device assembly of a game generation: moves the generated pack and the needed game archives into place.

    device_assemble.py --game GAME_DIR --pack PACK_ANDROID_DIR --output STAGING_DIR

Uses the same file selection and path checks as the private bundle (d2rm_private_bundle.inputs), but moves files
(same filesystem, no copy) into STAGING_DIR/data and STAGING_DIR/android, so the result has the layout the app's
runtime already reads. The sources are consumed.
"""
import argparse
import os
from pathlib import Path
import sys

HERE = Path(__file__).resolve().parent
TOOLS = HERE.parents[2] / "tools"
sys.path.insert(0, str(TOOLS))
import d2rm_private_bundle as bundle  # noqa: E402


def assemble(game, pack, output, product):
    game, pack, output = Path(game).resolve(), Path(pack).resolve(), Path(output).resolve()
    data = game / "RomFS" / "data"
    products = [line[8:].strip() for line in (pack / "pack_info.txt").read_text(encoding="utf-8").splitlines()
                if line.startswith("PRODUCT=")]
    if products != [product]:
        raise ValueError("The generated data does not match this app version.")
    if not output.is_dir() or any(output.iterdir()):
        raise ValueError("The output directory must exist and be empty.")
    files = bundle.inputs(data, pack)
    for name, source in files:
        target = output / name
        target.parent.mkdir(parents=True, exist_ok=True)
        os.replace(source, target)
    return len(files)


def main(argv=None):
    parser = argparse.ArgumentParser()
    parser.add_argument("--game", type=Path, required=True)
    parser.add_argument("--pack", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args(argv)
    product = (HERE.parents[2] / "PRODUCT").read_text(encoding="utf-8").splitlines()[0].strip()
    print("DMSTAGE\tassemble", flush=True)
    try:
        count = assemble(args.game, args.pack, args.output, product)
    except (OSError, ValueError) as error:
        print("DMERROR\t%s" % ("Assembling the game files failed: %s" % error), flush=True)
        return 1
    print("DMSTAGE\tassembled %d" % count, flush=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
