"""Mend the server's Noun XML of the enemies that have elite ids.

The installer's recap_parser cannot read a filled <eliteAssetIds>: it writes garbage into the list and
leaves out every field after it, or garbles the names of all that follow. Those enemies (35 of 5.3.0.103, 16 of them
the plain kind that levels are filled with) are then no creatures to the server, and stand still.
This writes the list and the rest again from the binary .Noun assets.

Layout, each offset checked against the 4936 nouns the parser gets right:
  +176 elite id array pointer, +180 count, +184 physics type, +188 density, +208 affectsNavMesh,
  +209 dynamicWall, +216 network, +218 combatant, +219 locomotion, +220 locomotion type,
  +224 spawn team, +228 island marker, +304 locomotion tuning pointer, +330 creature, +331 player,
  +332 spawned
  The noun ends with, in this order: the elite ids (8 bytes each), the physics key, the AI definition,
  the locomotion tuning (3 floats) when its pointer is set, the toon type and eight effect names.

Run again after the installer has rebuilt serverdata:
  python scripts/elite_nouns.py --game "<Darkspore folder>" [--serverdata DIR]
"""
import argparse
import os
import re
import struct

from phase_gambits import DEFAULT_GAME, fnv, payloads_of

NOUN_TYPE = 0x76A8F7D8
SUFFIX = ".Noun.xml"
# Where the damage starts: the list, or what follows it when the parser wrote no list at all.
DAMAGE = re.compile(r"^\t<(?:eliteAssetIds|physicsType)\b", re.MULTILINE)
PHYSICS_KEY = b"DefaultPhysics.prop\0"
TUNING = ("acceleration", "deceleration", "turnRate")
EFFECTS = ("modelEffect", "removalEffect", "meleeDeathEffect", "meleeCritEffect",
           "energyDeathEffect", "energyCritEffect", "plasmaDeathEffect", "plasmaCritEffect")


class Tail:
    """The end of a binary noun, read front to back."""

    def __init__(self, payload, at):
        self.payload, self.at = payload, at

    def text(self):
        end = self.payload.index(b"\0", self.at)
        value = self.payload[self.at:end].decode("latin-1")
        self.at = end + 1
        return value

    def floats(self, count):
        values = struct.unpack_from(f"<{count}f", self.payload, self.at)
        self.at += 4 * count
        return values


def elite_count(payload):
    return struct.unpack_from("<I", payload, 180)[0]


def rest_of(payload):
    """The XML from the elite ids to the end."""
    at = payload.rindex(PHYSICS_KEY)
    count = elite_count(payload)
    ids = struct.unpack_from(f"<{count}Q", payload, at - 8 * count)
    tail = Tail(payload, at)
    physics_key, definition = tail.text(), tail.text()
    has_tuning = struct.unpack_from("<I", payload, 304)[0] != 0
    tuning = tail.floats(3) if has_tuning else ()
    toon, effects = tail.text(), [tail.text() for _ in EFFECTS]
    if tail.at != len(payload):
        raise ValueError(f"{len(payload) - tail.at} bytes left over")

    def flag(offset):
        return "true" if payload[offset] else "false"

    lines = ["\t<eliteAssetIds>", *(f"\t\t<entry>0x{value:016X}</entry>" for value in ids), "\t</eliteAssetIds>"] if ids else ["\t<eliteAssetIds />"]
    fields = [
        ("physicsType", struct.unpack_from("<I", payload, 184)[0]),
        ("density", "%.5f" % struct.unpack_from("<f", payload, 188)[0]),
        ("physicsKey", physics_key),
        ("affectsNavMesh", flag(208)), ("dynamicWall", flag(209)),
        ("hasLocomotion", flag(219)), ("locomotionType", struct.unpack_from("<I", payload, 220)[0]),
        ("hasNetworkComponent", flag(216)), ("hasCombatantComponent", flag(218)),
        ("aiDefinition", definition),
        ("spawnTeamId", struct.unpack_from("<I", payload, 224)[0]), ("isIslandMarker", flag(228)),
        ("isCreature", flag(330)), ("isPlayer", flag(331)), ("isSpawned", flag(332)),
        ("toonType", toon), *zip(EFFECTS, effects),
    ]
    lines += [f"\t<{name}>{value}</{name}>" for name, value in fields]
    if tuning:
        lines += ["\t<locomotionTuning>", *(f"\t\t<{name}>{value:.5f}</{name}>" for name, value in zip(TUNING, tuning)), "\t</locomotionTuning>"]
    return "\n".join([*lines, "</noun>", ""])


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--game", default=DEFAULT_GAME, help="the Darkspore install folder")
    parser.add_argument("--serverdata", help="default: <game>/DarksporeBin/Server/data/serverdata")
    arguments = parser.parse_args()
    serverdata = arguments.serverdata or os.path.join(arguments.game, "DarksporeBin", "Server", "data", "serverdata")
    folder = os.path.join(serverdata, "noun")

    payloads = payloads_of(os.path.join(arguments.game, "Data", "AssetData_Binary.package"), NOUN_TYPE)
    mended = 0
    for file in sorted(os.listdir(folder)):
        name = file[:-len(SUFFIX)]
        payload = payloads.get(int(name, 16) if name.lower().startswith("0x") else fnv(name))
        if not file.endswith(SUFFIX) or payload is None or elite_count(payload) == 0:
            continue
        path = os.path.join(folder, file)
        with open(path, encoding="latin-1", newline="") as handle:
            text = handle.read()
        mended_text = text[:DAMAGE.search(text).start()] + rest_of(payload)
        with open(path, "w", encoding="utf-8", newline="") as handle:
            handle.write(mended_text)
        mended += 1
    print(f"{mended} nouns mended")


if __name__ == "__main__":
    main()
