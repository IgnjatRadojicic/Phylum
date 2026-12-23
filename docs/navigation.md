# Navigation

Where creatures can stand and walk, and how the server follows a walk. Client addresses are for
`Darkspore.exe` 5.3.0.103.

## The walking maps

EA shipped a finished walking map with every level: a BFX image in `Levels.package` (type
`0x1999AE0B`), named by the binary `.Level` asset at +24. `scripts/nav_maps.py` copies them to
`data/serverdata/navigation/<level>.bfx`. The format is Darkspin's finding (`server/navigation/bfx.go`,
MIT); it was checked on 1-1, where 611 of 630 spawn and obelisk markers lie on the map.

- A map has layers, one for each size of creature. A layer is a set of convex polygons that know
  their neighbours (`NavLayer`). `NavMesh` reads the file and picks the narrowest layer a creature
  fits on, by its footprint radius.
- Polygons that hang together make an island. 1-1 has five, joined only by teleporters.
- The map knows walkable ground only: no doors or breakables (see Obstacles), and not how high a wall is.
- A level without a map still works: every point counts as good ground, as before.

`Navigation` answers the questions the scripts and the server ask: the nearest ground, whether a
creature can get to a point, how far it slides or rolls toward one, and the way there.

| Script function | Client | Rule |
| --- | --- | --- |
| `GetClosestPosition`, `GetClosestPositionFromPoint` | 0xa0a1f0, 0xa0a2c0 | nearest ground on the creature's layer, or on the last layer but one |
| `GetClosestReachablePosition` | 0xa0a540 | nearest ground on the creature's island |
| `IsPositionReachable` | 0xa0a450 | on the island, within 0.1 across and 5 up or down |
| `IsPositionReachableExact` | 0xa0a4d0 | the same, from 0.1 below to 1 above |
| `FindBallRollPosition` | 0xa0a600 | the last reachable spot toward the point, at most 50 away |
| `JumpInDirection`, `SlideToPoint` | 0xa15240 | lands where the ground ends, if that comes first |

## Obstacles

What stands on the ground but is not in the map is an obstacle: on 1-1 only what the layout picks
(breakables, obelisks, horde doors) stands on walkable ground. The client's rule (0x9e7620): the noun
is fixed, has physics and no locomotion, and the object's collision is on (`Noun::BlocksWalking`,
`Instance::UpdateObstacle`). So a door blocks once its collision is turned on, and a breakable stops
blocking when it breaks.

`Obstacles` keeps them as upright boxes. A route that meets one goes round it by the corners of the
boxes in its way (`Navigation::Detour`), or ends in front of it when there is no way round. The client
cuts the boxes out of its map instead, so its corners may differ a little.

Creatures are no obstacles to each other here, and shots pass through all of these but breakables.

## Walks

The client walks every creature except the player's own hero to its *partial goal*, each tick
(0x9ea1a0). It takes how far the partial goal lies from the goal off the stop distance. So the server:

1. finds the route (A* over the polygons, then pulled tight round the corners),
2. ends it short by the stop distance,
3. sends the first corner as the partial goal, and each next one 0.1 s before the corner in front of
   it is reached, so the creature does not stop there (`WalkTimer::TakeNextCorner`),
4. moves its own copy along the route at the same speed, slows and hastes included.

The player's own client finds the hero's way itself, so a hero gets no corners. The server follows the
same route until the next command says where the hero is.
