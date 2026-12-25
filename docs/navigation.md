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
- The layer is settled once, when the creature is made (its mover, 0x9e7620; read back at 0x9e6720), so
  the size that counts is the one it was made with (`Object::GetWalkingRadius`). An elite grows after that.
  Most levels have layers up to 1.77 and then only one of 3.89 for giants, which covers little of the
  ground: a creation packet with the grown size made the client put an elite of 1.94 on the nearest giants'
  ground, up to a level away, while the server had it beside the hero.
- The client makes the mover at the end of the step in which it read of the creature (0x9bcb80 in 0x9bf1b0),
  by the size it has then. So the server sends the size it was made with, asks each client with a ping, and
  tells what it has grown once all have answered (`Newcomers`, `PingQueue`). That is ours: how EA's server
  timed it is not known, and the client answers a ping with its own clock only.
- In the Arena (game type 3) the client never uses a layer above 2.5 (0x9e6160). We have no Arena yet.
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
boxes in its way (`Detour`). Where they leave no gap it takes another way through the map, if
there is one (`Navigation::LongWay`): some layouts close a ramp with wreckage and invisible boxes, such as
one of 10-3. Else it ends in front of the obstacle, and stays there however often it asks again. The map
does not know the boxes, so the way through a gate can bend at a corner inside it; a leg that ends
inside a box therefore counts as blocked (`Obstacles::FirstContact`). The client
cuts the boxes out of its map instead, so its corners may differ a little.

Creatures are kept off each other in another way (below), and shots pass through all of these but breakables.

A place inside an obstacle is moved out by the obstacle's nearest side. A tree can stand on the edge of the
ground, though, and the ground nearest to a place beyond the edge is then inside it: the other sides are tried
too (`Navigation::FreeGround`).

## Bodies that keep each other off

In the original each creature is a NavPower
*mover*, and the movers push each other away in the library's own step (0xa36060, called by the walk 0x9ea1a0).
The mover is made at 0x9e7620:

| Setting | Value |
|---|---|
| `m_radius` | the creature's radius when it was made (0x9d70e0) |
| `m_outerCushion`, `m_outerCushionAcc` | 0.25, and a push of 5 |
| `m_innerCushion`, `m_innerCushionAcc` | 0.1, and a push of 10 |
| `m_bulk` | 1 for all, so nobody weighs more |
| Acceleration | the noun's own, or 30 |

Who keeps off whom (0x9e6370), as `m_repulsorIdentityFlags` and `m_repulsorBlockageFlags`:

| Creature | Is kept off by |
|---|---|
| An enemy | everyone: other enemies, heroes, pets |
| A hero | other teams, but not allies and no pets |
| A hero's pet | other teams |
| One without collision (object + 0x284) | nobody, and it keeps nobody off |

How the library turns the pushes into steps has not been read. The client shows the outcome: a crowd stands with
2.1 to 2.3 between neighbours, which is the sum of their radii, and jams at the foot of a ramp. The server gets
there in its own way (`Crowd`, `Locomotion::KeepOffOthers`):

- A step that would bring two bodies closer than their radii is turned aside, up to a right angle, or not made. Those
  that touch already may part. A hero is not held on the server: it goes where its own client says.
- Our own rule, so that nobody is stuck for good: after 3 seconds without getting on, an enemy goes through the
  others for a second, or ends its walk if it is within 6 of the goal.
- Standing creatures are not pushed. The client does that, so a group made on one spot is drawn apart.

A new obstacle, such as the fence of a horde, gives every walk under way a new route (`Instance::UpdateObstacle`).
Without that, whoever was on the way through a gate as it shut went on through it.

Scripts change who takes part: `nGameObject.SetNavCollision(id, false)` for a charge, which nobody pushes aside (+0x284, `DisableRepulsion` on the wire), and `nPhysics.RemovePhysicsForObject` and `AddPhysicsForObject` for whether an object is in the way at all (+0x60, `HasCollision`). The death scripts call the latter, so a wreck whose script does not stays solid. A client that is told a hero has no collision removes the body it walks with, so a revived hero has to get it back.

Being invisible takes no body away (0x9bc9d0 and 0xa188d0 look at `HasCollision` alone). A hero swapped out therefore loses its collision as well (`Object::SetInSquadReserve`): with it, enemies stood still behind a hero nobody could see. The original goes further: `UndeployPlayerObject` (0x9be400) keeps the hero's health and power with the player and deletes the object.

## Walks

The client walks every creature except the player's own hero to its *partial goal*, each tick
(0x9ea1a0). It takes how far the partial goal lies from the goal off the stop distance. So the server:

1. finds the route (A* over the polygons, then pulled tight round the corners),
2. ends it within the stop distance of the goal. A way to an obelisk ends at its edge already, since it
   is an obstacle, and that part counts towards the distance (`StopShort`),
3. sends the first corner as the partial goal, and each next one 0.1 s before the corner in front of
   it is reached, so the creature does not stop there (`WalkTimer::TakeNextCorner`),
4. moves its own copy along the route at the same speed, slows and hastes included.

The player's own client finds the hero's way itself, so a hero gets no corners. The server follows the
same route until the next command says where the hero is.
