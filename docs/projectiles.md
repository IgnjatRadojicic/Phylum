# How projectiles work

What we learned from the game's scripts, the client and the [darkspin](https://github.com/darkspinnet/darkspin) project.

## The client flies them

The server does not send a projectile's position while it flies. The client flies its own copy from one locomotion update. The server flies a copy too, only to work out hits and landings.

For each shot the client gets:

1. `ObjectCreate`, at the launch position
2. `ServerEvent`, attaching the trail effect, which is what you see because projectile nouns have no model
3. `LocomotionDataUpdate`, with the projectile or lob parameters
4. `ObjectDelete`, when the script finishes

Sending teleports instead pins the shot at the hero. Every new object starts with goal flag `0x20`, which means teleport, so projectiles skip that rule in `Instance::SendObjectUpdate`.

## What scripts expect

| Call | Arguments | Gives back |
| --- | --- | --- |
| `nThread.WaitForProjectile` | agent, projectile, parameters, target, validator | hit id, whether it hit anything (a creature or the ground), x, y, z, range left |
| `nThread.WaitForLobbedProjectile` | agent, projectile, x, y, z, height, flight time, speed, strikes ground only, bounces, restitution, stop bounce on creatures | x, y, z, and a fourth value we do not send |
| `nThread.CreateThreadForObject` | object, function, arguments | nothing |
| `nGameObject.GetCenterPoint` | object | x, y, z |
| `nGameObject.GetOrientation` | object | four values, only ever handed back to the engine |
| `nUtil.GetAsset` | name | an id, the hash of the full name |

Projectile parameters use the engine's field names, such as `mSpeed` and `mRange`. `mDirection` is a plain list of three numbers.

A script loops on `WaitForProjectile`. A normal shot stops at its first hit. A piercing shot passes the range left into its next call, so hits wait in a queue and come back one at a time.

A shot's caster data travels on the projectile through `SetAttributeSnapshot`, and `TakeDamage` needs it when the shot lands.

## Flight

`ProjectileMotion` follows the client's rules, or the server's hits come at other times than the player sees them.

- Straight (client 0xa2fc20): the speed grows by the acceleration first, then the shot moves. The step is multiplied by 1 plus the shot's `MovementSpeedBuff`.
- Homing (0xa30450, turn 0xa2e8b0): a level turn of at most the turn rate times the tick, pi radians a second unless the script sets one. A shot already within a cosine of 0.99 of its target is left alone.
- The caster's `RangeIncrease` and `ProjectileSpeedIncrease` count from the launch (0xa0fbe0).
- `homingTargetValidator` runs on every tick and can hand the shot a new target. That is how Affliction Bolt hops between enemies and comes back.

## Hits

`ProjectileSweep` tests the whole path of a tick, so a fast shot cannot jump over a mob. It sweeps the projectile's box, from its noun's `creatureCollisionVolume`, against a box around each mob, so a shot can pass over a short mob. A mob's box comes from its footprint and height.

Hits are ordered by distance along the path, then the intended target, then lowest object id. A shot stops at its range, and a contact right at the end of its range is a miss.

## Lobs

`LobArc` holds the curve: steady speed along the ground, with height as `start + linear * distance + quadratic * distance * distance`. The lob data block is 84 bytes and carries the start, destination, height and duration as well as the curve.

## Circling

Drones, trapped souls and the ends of the Citadel boss turrets' beams circle their owner (movement type 5, client
0xa2f2f0): owner + direction x radius + height, the direction turning about the owner's up axis by speed x time /
radius. `Orbit` holds the rule. The client flies it by itself, so the server only follows along and sends nothing. It
does not turn the object to face along the circle, as the client does.

## Rolling

The Citadel's rolling grenade (movement type 7, client 0xa31750) keeps its speed along the ground, up and down slopes,
and ends at ground too steep to roll over. Everything else is the straight flight's. The heights come from the walking
map, so walls that stand on it do not stop the grenade.

## Turned round and shot down

Andromeda's `RepulsionWave` turns enemy shots back and gives them to its own side: `SetLinearVelocity`,
`SetInitialDirection` (0xa0b120, which also counts up the "reflected" number that tells the client to look again),
`SetTeam`, and `ForceClientUpdate`. The shot's hits follow from its new team. SRS-42's `MissileTempestSupport` shoots
them down with `TriggerFalseCollision` (0xa03700): the shot ends where it is, as if it had met the ground.

## Approximate or missing

- Shots ignore walls, because the server cannot test level geometry.
- The server does not fly the homing delay (only Zelem's ranged attack sets one) or the weave (client 0xa2e770).
  The client does: the weave is SRS-42's rockets, and the server sends how far and which way (`PackWeave`).
- Bounces are approximate on the server: each keeps its ground speed and is shorter by the restitution. Only `Trapper_Grenade` bounces.
- A lob never hits a creature in flight, and bounces do not stop on creatures on the server, whatever the script asks.
- The fourth result of a lob is not sent. In the toss template it only reaches `ProjectileLanded`, which is empty there.
- The smallest mob radius (0.5) and the script tick time (0.05 seconds) are chosen values.
- Velocity reaches the client in an `ObjectUpdate` just after `ObjectCreate`. Darkspin puts it in the create packet, which would mean reordering the launch, since the effect needs the object to exist first.

## Script data worth knowing

`BoulderToss` has a `damageCoefficient` of 0, and the toss template only deals damage above 0, so it lands without hurting anything.

Basic attacks use the caster's weapon damage, so a test caster needs one. `Trapper_Grenade` and `VoodooTempestBasic` do nothing without it.

## Where a shot from above lands

The server sends the point (`expectedGeoCollision`), and the client ends the flight there (0xa2fc20, the
point at locomotion +0x84). The original found it by sweeping the flight through the level (0xa33800).

**Approximate:** this server has no level geometry, so Thunderstorm's bolts and falling rocks land at the
height of the nearest creature (`FallingShot`). On level ground that is exact; beside a ledge a bolt can
burst too high or too low. Shots across the level are not stopped by walls.
