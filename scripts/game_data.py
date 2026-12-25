"""Mends the server data that the game's installer leaves out or garbles. Run it once after the first launch has
extracted the data, and again whenever that data is rebuilt. Running it twice does no harm.

  python scripts/game_data.py --game "<Darkspore folder>"
"""
import argparse
import os
import subprocess
import sys

from phase_gambits import DEFAULT_GAME

STEPS = {
    "phase_gambits.py": "what creatures do in a fight",
    "ai_definitions.py": "who fights at all, and how a boss changes when he is hurt",
    "nav_maps.py": "the walking map of each level",
    "wall_shapes.py": "the walls and ground that shots stop at",
    "challenge_values.py": "what each enemy costs in a horde, and its rank",
    "elite_nouns.py": "enemies that were cut off",
    "hero_pictures.py": "the heroes' pictures, which a new player's game waits for at the login",
    "player_pictures.py": "the players' portraits, for the profile page",
}


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--game", default=DEFAULT_GAME, help="the Darkspore install folder")
    args = parser.parse_args()

    data = os.path.join(args.game, "DarksporeBin", "Server", "data", "serverdata")
    if not os.path.isdir(data):
        sys.exit(f"No server data in {data}\nStart the launcher once and let it extract the game's files, then run this again.")

    here = os.path.dirname(os.path.abspath(__file__))
    for script, what in STEPS.items():
        print(f"{script}: {what}", flush=True)
        if subprocess.run([sys.executable, os.path.join(here, script), "--game", args.game]).returncode != 0:
            sys.exit(f"{script} failed; the steps after it have not run")
    print("The server data is complete.")


if __name__ == "__main__":
    main()
