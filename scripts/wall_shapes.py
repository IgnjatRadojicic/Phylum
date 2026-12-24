"""Take the levels' solid shapes out of the game's packages, for the server's shots to stop at.

Levels.package keeps them as cooked PhysX shapes, in the package group of the level's walking map:
  0x76E1259D  a convex body: after "CVHL" and a version, the counts of corners and faces. The corners are floats
              from 24 bytes after the counts, then one number, then three one-byte corner numbers for each face
  0x2AE9952D  where one body stands, big-endian: body instance (+4), flags (+16), then a scale if the flags' lowest
              bit is set, a turn (9 floats, corner x turn) and a position. The scale is in the body's corners already
  0x2699C284  the ground, one triangle mesh: flags (+12), counts (+28), corners (+36), then the triangles

Writes data/serverdata/walls/<level>.walls, little-endian: "WALL", the number of pieces, then for each piece whether
it is a closed body (1) or a patch of ground (0), its corner and triangle counts, the corners in the level (3 floats
each) and the triangles (3 numbers of two bytes each). A body's triangles run anticlockwise seen from outside.

Run again after the installer has rebuilt serverdata:
  python scripts/wall_shapes.py --game "<Darkspore folder>" [--serverdata DIR]
"""
import argparse
import collections
import os
import struct

from nav_maps import LEVEL_TYPE, NAVIGATION_TYPE
from phase_gambits import DEFAULT_GAME, assets_of, fnv, payloads_of

BODY_TYPE = 0x76E1259D
PLACEMENT_TYPE = 0x2AE9952D
GROUND_TYPE = 0x2699C284
PATCH_SIZE = 16  # Metres. The server looks at whole pieces first, so the ground comes in patches.


def body_of(payload):
    """A cooked convex body as (corners, triangles)."""
    at = payload.index(b"CVHL") + 8
    corner_count, face_count = struct.unpack_from("<II", payload, at)
    corners = [struct.unpack_from("<3f", payload, at + 24 + 12 * k) for k in range(corner_count)]
    at += 24 + 12 * corner_count + 4
    return corners, [tuple(payload[at + 3 * k:at + 3 * k + 3]) for k in range(face_count)]


def placed(corners, payload):
    """The corners where a placement puts them."""
    scaled = struct.unpack_from(">H", payload, 16)[0] & 1
    numbers = struct.unpack_from(">12f", payload, 22 if scaled else 18)
    turn, position = numbers[:9], numbers[9:]
    return [tuple(sum(corner[row] * turn[row * 3 + axis] for row in range(3)) + position[axis] for axis in range(3))
            for corner in corners]


def faces_outward(corners, triangle, middle):
    a, b, c = (corners[k] for k in triangle)
    u, v = [b[k] - a[k] for k in range(3)], [c[k] - a[k] for k in range(3)]
    normal = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
    return sum(normal[k] * (a[k] - middle[k]) for k in range(3)) >= 0


def outward(corners, triangles):
    middle = [sum(corner[k] for corner in corners) / len(corners) for k in range(3)]
    return [(a, b, c) if faces_outward(corners, (a, b, c), middle) else (a, c, b) for a, b, c in triangles]


def ground_patches(payload):
    """The ground mesh cut into patches of (corners, triangles)."""
    flags = struct.unpack_from("<I", payload, 12)[0]
    corner_count, triangle_count = struct.unpack_from("<II", payload, 28)
    corners = [struct.unpack_from("<3f", payload, 36 + 12 * k) for k in range(corner_count)]
    kind = "B" if flags & 8 else "H" if flags & 16 else "I"
    numbers = struct.unpack_from(f"<{triangle_count * 3}{kind}", payload, 36 + 12 * corner_count)

    patches = collections.defaultdict(list)
    for first in range(0, len(numbers), 3):
        triangle = numbers[first:first + 3]
        patches[tuple(int(sum(corners[k][axis] for k in triangle) / 3 // PATCH_SIZE) for axis in range(2))].append(triangle)
    for triangles in patches.values():
        used = sorted({k for triangle in triangles for k in triangle})
        place = {k: new for new, k in enumerate(used)}
        yield [corners[k] for k in used], [tuple(place[k] for k in triangle) for triangle in triangles]


def piece(closed, corners, triangles):
    return (struct.pack("<III", closed, len(corners), len(triangles))
            + b"".join(struct.pack("<3f", *corner) for corner in corners)
            + b"".join(struct.pack("<3H", *triangle) for triangle in triangles))


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--game", default=DEFAULT_GAME, help="the Darkspore install folder")
    parser.add_argument("--serverdata", help="default: <game>/DarksporeBin/Server/data/serverdata")
    arguments = parser.parse_args()
    serverdata = arguments.serverdata or os.path.join(arguments.game, "DarksporeBin", "Server", "data", "serverdata")
    packages = os.path.join(arguments.game, "Data")
    shapes = os.path.join(packages, "Levels.package")

    levels = payloads_of(os.path.join(packages, "AssetData_Binary.package"), LEVEL_TYPE)
    groups = {instance: group for group, instance, _ in assets_of(shapes, NAVIGATION_TYPE)}
    bodies = {(group, instance): body_of(payload) for group, instance, payload in assets_of(shapes, BODY_TYPE)}
    grounds = {group: payload for group, _, payload in assets_of(shapes, GROUND_TYPE)}
    placements = collections.defaultdict(list)
    for group, _, payload in assets_of(shapes, PLACEMENT_TYPE):
        placements[group].append(payload)

    folder = os.path.join(serverdata, "walls")
    os.makedirs(folder, exist_ok=True)
    written = 0
    for file in sorted(os.listdir(os.path.join(serverdata, "level"))):
        name = file.split(".")[0]
        level = levels.get(fnv(name))
        group = groups.get(struct.unpack_from("<I", level, 24)[0]) if level and len(level) >= 32 else None
        if group is None:
            continue
        pieces = [piece(0, *patch) for patch in ground_patches(grounds[group])] if group in grounds else []
        for payload in placements[group]:
            corners, triangles = bodies[group, struct.unpack_from(">I", payload, 4)[0]]
            corners = placed(corners, payload)
            pieces.append(piece(1, corners, outward(corners, triangles)))
        with open(os.path.join(folder, name + ".walls"), "wb") as handle:
            handle.write(b"WALL" + struct.pack("<I", len(pieces)) + b"".join(pieces))
        written += 1
    print(f"the solid shapes of {written} levels written")


if __name__ == "__main__":
    main()
