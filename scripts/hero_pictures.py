"""Take the heroes' pictures out of the game's packages, for the server to hand out.

A new player's game asks the server for the picture of every hero, and waits at the login until it has them all.
PreBaked.package holds the same pictures. Beside each lies a label (0x030BDEE3) with the picture's own number and,
at +8, big-endian, the asset number that the hero's noun has as assetId. Every picture is written as it is to
data/www/static/template_png/<noun number>_thumb.png.

Run again after the installer has rebuilt the server data:
  python scripts/hero_pictures.py --game "<Darkspore folder>" [--data DIR]
"""
import argparse
import glob
import os
import re
import struct
import sys

from phase_gambits import DEFAULT_GAME, assets_of, fnv

PICTURE_TYPE = 0x2F7D0004
LABEL_TYPE = 0x030BDEE3
SMALL_PICTURES = 0x40626200  # The group of those with 128 x 128 pixels


def heroes_of(serverdata):
    """{asset number: noun number} of every hero."""
    heroes = {}
    for path in glob.glob(os.path.join(serverdata, "noun", "PC_*.Noun.xml")):
        with open(path, encoding="utf-8", errors="replace") as handle:
            asset = re.search(r"<assetId>(\w+)</assetId>", handle.read())
        if asset:
            heroes[int(asset[1], 0)] = fnv(os.path.basename(path)[:-len(".xml")])
    return heroes


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--game", default=DEFAULT_GAME, help="the Darkspore install folder")
    parser.add_argument("--data", help="default: <game>/DarksporeBin/Server/data")
    arguments = parser.parse_args()
    data = arguments.data or os.path.join(arguments.game, "DarksporeBin", "Server", "data")
    package = os.path.join(arguments.game, "Data", "PreBaked.package")

    heroes = heroes_of(os.path.join(data, "serverdata"))
    labels = ((picture, struct.unpack_from(">I", label, 8)[0])
              for group, picture, label in assets_of(package, LABEL_TYPE) if group == SMALL_PICTURES)
    names = {picture: heroes[asset] for picture, asset in labels if asset in heroes}

    folder = os.path.join(data, "www", "static", "template_png")
    os.makedirs(folder, exist_ok=True)
    written = set()
    for group, picture, payload in assets_of(package, PICTURE_TYPE):
        if group == SMALL_PICTURES and picture in names:
            with open(os.path.join(folder, f"{names[picture]}_thumb.png"), "wb") as handle:
                handle.write(payload)
            written.add(names[picture])
    print(f"{len(written)} hero pictures written")
    if missing := set(heroes.values()) - written:
        sys.exit(f"no picture for {len(missing)} heroes: {sorted(missing)}")


if __name__ == "__main__":
    main()
