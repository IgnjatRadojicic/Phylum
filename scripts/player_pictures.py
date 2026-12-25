"""Take the players' portraits out of the game's packages, for the server to hand out.

The profile page in the game asks the server for the portrait of a player. UI.package holds all of them, under the name
that the game itself uses for them (avatar0 to avatar16, the avatar_id of a save). Each is written as it is to
data/www/static/avatar_png/<avatar_id>.png. Without them the page works, but shows no portrait.

Run again after the installer has rebuilt the server data:
  python scripts/player_pictures.py --game "<Darkspore folder>" [--data DIR]
"""
import argparse
import os
import sys

from phase_gambits import DEFAULT_GAME, assets_of, fnv

PICTURE_TYPE = 0x2F7D0004
COUNT = 17


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--game", default=DEFAULT_GAME, help="the Darkspore install folder")
    parser.add_argument("--data", help="default: <game>/DarksporeBin/Server/data")
    arguments = parser.parse_args()
    data = arguments.data or os.path.join(arguments.game, "DarksporeBin", "Server", "data")

    names = {fnv(f"avatar{number}"): number for number in range(COUNT)}
    folder = os.path.join(data, "www", "static", "avatar_png")
    os.makedirs(folder, exist_ok=True)
    written = set()
    for _, picture, payload in assets_of(os.path.join(arguments.game, "Data", "UI.package"), PICTURE_TYPE):
        if picture in names:
            with open(os.path.join(folder, f"{names[picture]}.png"), "wb") as handle:
                handle.write(payload)
            written.add(names[picture])
    print(f"{len(written)} portraits written")
    if missing := set(range(COUNT)) - written:
        sys.exit(f"no portrait {sorted(missing)}")


if __name__ == "__main__":
    main()
