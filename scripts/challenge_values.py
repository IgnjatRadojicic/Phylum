"""Write each enemy's challengeValue and npcRank into the server's NonPlayerClass XML.

The first is what the spawn director pays for the enemy, and recap_parser leaves it out. The rank (1 to
3) is that of its abilities, and the parser writes the NPC type in its place. The binary
.NonPlayerClass assets hold them at +36 and +72 (the client reads the rank there, 0x9e4b50).

Run again after the installer has rebuilt serverdata:
  python scripts/challenge_values.py --game "<Darkspore folder>" [--serverdata DIR]
"""
import argparse
import os
import re
import struct

from phase_gambits import DEFAULT_GAME, fnv, payloads_of

NON_PLAYER_CLASS_TYPE = 0xD117AFCA
CHALLENGE_VALUE_OFFSET = 36
RANK_OFFSET = 72
SUFFIX = ".NonPlayerClass.xml"
OLD = re.compile(r"\s*<challengeValue>[^<]*</challengeValue>")
RANK = re.compile(r"(\s*)<npcRank>[^<]*</npcRank>")


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--game", default=DEFAULT_GAME, help="the Darkspore install folder")
    parser.add_argument("--serverdata", help="default: <game>/DarksporeBin/Server/data/serverdata")
    arguments = parser.parse_args()
    serverdata = arguments.serverdata or os.path.join(arguments.game, "DarksporeBin", "Server", "data", "serverdata")
    folder = os.path.join(serverdata, "nonplayerclass")

    payloads = payloads_of(os.path.join(arguments.game, "Data", "AssetData_Binary.package"), NON_PLAYER_CLASS_TYPE)
    written = 0
    for file in sorted(os.listdir(folder)):
        if not file.endswith(SUFFIX):
            continue
        name = file[:-len(SUFFIX)]
        payload = payloads.get(int(name, 16) if name.lower().startswith("0x") else fnv(name))
        path = os.path.join(folder, file)
        with open(path, encoding="utf-8", newline="") as handle:
            text = OLD.sub("", handle.read())
        if payload is None or not RANK.search(text):
            print(f"no challenge value for {file}")
            continue
        value = struct.unpack_from("<i", payload, CHALLENGE_VALUE_OFFSET)[0]
        rank = struct.unpack_from("<i", payload, RANK_OFFSET)[0]
        text = RANK.sub(rf"\1<challengeValue>{value}</challengeValue>\1<npcRank>{rank}</npcRank>", text, count=1)
        with open(path, "w", encoding="utf-8", newline="") as handle:
            handle.write(text)
        written += 1
    print(f"{written} challenge values and ranks written")


if __name__ == "__main__":
    main()
