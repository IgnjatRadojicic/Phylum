"""Write the game's real aggroType into the server's AI definition XML.

The installer's recap_parser writes stray memory for it in some files and 0 in others. The binary
.AIDefinition assets hold 0 (fights) or 2 (never does: breakable scenery, obelisks, hazards), at +120.

Run again after the installer has rebuilt serverdata:
  python scripts/aggro_types.py --game "<Darkspore folder>" [--package P] [--definitions DIR]
"""
import argparse
import os
import re
import struct
import sys

from phase_gambits import DEFAULT_GAME, fnv, payloads_of

AI_DEFINITION_TYPE = 0xEEEB0E31
AGGRO_TYPE_OFFSET = 120
FIELD = re.compile(r"<aggroType>[^<]*</aggroType>")


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--game", default=DEFAULT_GAME, help="the Darkspore install folder")
    parser.add_argument("--package", help="default: <game>/Data/AssetData_Binary.package")
    parser.add_argument("--definitions", help="default: <game>/DarksporeBin/Server/data/serverdata/aidefinition")
    arguments = parser.parse_args()
    package = arguments.package or os.path.join(arguments.game, "Data", "AssetData_Binary.package")
    folder = arguments.definitions or os.path.join(arguments.game, "DarksporeBin", "Server", "data", "serverdata", "aidefinition")

    payloads = payloads_of(package, AI_DEFINITION_TYPE)
    changed = missing = 0
    for file in sorted(os.listdir(folder)):
        if not file.endswith(".AIDefinition.xml"):
            continue
        name = file[:-len(".AIDefinition.xml")]
        payload = payloads.get(int(name, 16) if name.lower().startswith("0x") else fnv(name))
        path = os.path.join(folder, file)
        with open(path, encoding="utf-8", newline="") as handle:
            before = handle.read()
        if payload is None or not FIELD.search(before):
            missing += 1
            print(f"nothing to repair {file} with", file=sys.stderr)
            continue
        value = struct.unpack_from("<I", payload, AGGRO_TYPE_OFFSET)[0]
        after = FIELD.sub(f"<aggroType>{value}</aggroType>", before)
        if after != before:
            with open(path, "w", encoding="utf-8", newline="") as handle:
                handle.write(after)
            changed += 1
    print(f"{changed} AI definitions repaired, {missing} skipped")


if __name__ == "__main__":
    main()
