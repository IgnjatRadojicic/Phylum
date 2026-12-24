# Walls

What stops a shot and blocks the sight, and where the shapes come from. Client addresses are for
`Darkspore.exe` 5.3.0.103.

## The shapes

EA shipped the solid shapes of every level ready for its physics engine, in `Levels.package`, in the package
group of the level's walking map. `scripts/wall_shapes.py` puts them where they stand and writes one file for
each level, `data/serverdata/walls/<level>.walls`. Its first lines describe the formats.

- Convex bodies (type `0x76E1259D`) and their placements (`0x2AE9952D`): walls, rocks, pillars, floors. 1-1 has
  690, Cryos 3 has 2543.
- One ground mesh (`0x2699C284`), which the script cuts into patches of 16 m.
- Checked on all 24 campaign levels and the tutorial: walkable spots less than 8 m apart see each other at chest
  height in every case, and 99 to 100 of 100 walkable spots have ground within 2 m.
- Doors and breakables are objects, not part of these shapes, and do not stop a shot.

`LevelGeometry` holds the shapes and answers one question: where does a ball that moves along a line first touch
something solid? `SphereSweep` does the sum for one triangle. A shot of 30 m costs up to 0.06 ms. A level without
a file still works, but nothing stops a shot there, not even the ground: run the script again after an update.

## Who asks

| Who | Client | Rule |
| --- | --- | --- |
| A shot as it starts | 0xa2e320 | its whole flight, with the ball of its noun's `otherCollisionVolume`. The point goes to the client as `expectedGeoCollision`, which ends its copy of the flight there |
| A shot in flight without such a point | 0xa2fc20, 0xa30450 | each step: homing shots, and shots that were pushed or turned round |
| A thrown shot | 0xa30d60 | each step until it first comes down |
| `nPhysics.DistanceToTerrain` | 0xa09830 | a line, for beams |
| `nPhysics.IsInLineOfSight` | 0xa09710, 0x9e4c10 | from the creature's middle to the same height above the target. Whatever it touches at the start does not count |
| An enemy before each cast | 0x9e0660, 0x9dd800 | the sight test, unless the ability's script has its own `IsAbleToHit` (blinks and cages do). Without a view it goes nearer with each try, then around its target (ours: where the original sent it is not in the client) |

A shot whose parameters say `mIgnoreGroundCollide` flies through everything. The rolling grenade does not ask
either, in the original too.

## Approximate

- The sight test moves a ball as wide as half the creature. The original moves a box of half its size.
- A shot ends at the point where it touches the wall. The original's record has a point too, but whether that is the
  point of contact or the middle of the shot was not seen.
- A thrown shot may touch the ground within 1 m of its landing, since that is the landing. After its first
  bounce nothing stops it.
- The original refuses a hero's cast at a target out of sight too (0x9e0660 gives 4). The client asks the same
  question before it sends the cast, so the server does not ask again.
