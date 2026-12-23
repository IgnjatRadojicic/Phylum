"""Take the levels' walking maps out of the game's packages, for the server to read.

Each binary .Level asset names its map, a BFX navigation image in Levels.package: instance at +24, type
at +28. Every map is written as it is to data/serverdata/navigation/<level>.bfx.

Run again after the installer has rebuilt serverdata:
  python scripts/nav_maps.py --game "<Darkspore folder>" [--serverdata DIR]
"""
import argparse
import os
import struct

from phase_gambits import DEFAULT_GAME, fnv, payloads_of

LEVEL_TYPE = 0xB9193960
NAVIGATION_TYPE = 0x1999AE0B


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--game", default=DEFAULT_GAME, help="the Darkspore install folder")
    parser.add_argument("--serverdata", help="default: <game>/DarksporeBin/Server/data/serverdata")
    arguments = parser.parse_args()
    serverdata = arguments.serverdata or os.path.join(arguments.game, "DarksporeBin", "Server", "data", "serverdata")
    packages = os.path.join(arguments.game, "Data")

    levels = payloads_of(os.path.join(packages, "AssetData_Binary.package"), LEVEL_TYPE)
    maps = payloads_of(os.path.join(packages, "Levels.package"), NAVIGATION_TYPE)
    folder = os.path.join(serverdata, "navigation")
    os.makedirs(folder, exist_ok=True)
    written = 0
    for file in sorted(os.listdir(os.path.join(serverdata, "level"))):
        name = file.split(".")[0]
        level = levels.get(fnv(name))
        if level is None or len(level) < 32:
            continue
        instance, kind = struct.unpack_from("<II", level, 24)
        if kind == NAVIGATION_TYPE and instance in maps:
            with open(os.path.join(folder, name + ".bfx"), "wb") as handle:
                handle.write(maps[instance])
            written += 1
        else:
            print(f"no walking map for {name}")
    print(f"{written} walking maps written")


if __name__ == "__main__":
    main()
