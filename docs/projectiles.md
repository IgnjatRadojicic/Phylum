# How projectiles work

What we learned from the game's scripts, the client and the [darkspin](https://github.com/darkspinnet/darkspin) project.

## The client flies them

The server does not send a projectile's position while it flies. The client flies its own copy from one locomotion update. The server flies a copy too, only to work out hits and landings.

For each shot the client gets:

1. `ObjectCreate`, at the launch position
2. `ServerEvent`, attaching the trail effect, which is what you see because projectile nouns have no model
3. `LocomotionDataUpdate`, with the projectile or lob parameters
4. `ObjectDelete`, when the script finishes

The locomotion update must follow the create at once, not at the next tick (`Instance::SendFlight`). The create says "thrown", and the client ends a throw it has no data for in its next picture, at 0,0,0. Items from obelisks were lost that way on fast machines, because their script runs between two ticks.

What an item is (`LootDataUpdate`) goes right behind the create as well (`Instance::SendObjectCreate`). When it came with the next tick, the client sometimes drew a picture before it, and those items stood without a model for good, all of one moment together.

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
- A homing shot with a delay (only the Homing Striker's, 1 second) flies straight that long, stands as long at a speed of 0.0001, then leaves right at its target, and so on (0xa30450, `HomingDelay`).
- The caster's `RangeIncrease` and `ProjectileSpeedIncrease` count from the launch (0xa0fbe0).
- `homingTargetValidator` runs on every tick and can hand the shot a new target. That is how Affliction Bolt hops between enemies and comes back.

## Hits

`ProjectileSweep` tests the whole path of a tick, so a fast shot cannot jump over a mob. It sweeps the projectile's box, from its noun's `creatureCollisionVolume`, against a box around each mob, so a shot can pass over a short mob. A mob's box comes from its footprint and height.

Hits are ordered by distance along the path, then the intended target, then lowest object id. A shot stops at its range, and a contact right at the end of its range is a miss. The range counts by the way flown, added up step by step (0xa08a50), so a shot that flies a curve gets less far.

## Lobs

`LobArc` holds the curve: steady speed along the ground, with height as `start + linear * distance + quadratic * distance * distance`. The lob data block is 84 bytes and carries the start, destination, height and duration as well as the curve.

## Circling

Drones, trapped souls and the ends of the Citadel boss turrets' beams circle their owner (movement type 5, client
0xa2f2f0): owner + direction x radius + height, the direction turning about the owner's up axis by speed x time /
radius. `Orbit` holds the rule. The client flies it by itself, so the server only follows along and sends nothing. It
does not turn the object to face along the circle, as the client does.

## Walls and ground

Straight, homing and thrown shots end at the level's walls and ground. See [walls.md](walls.md).

## Rolling

The Citadel's rolling grenade (movement type 7, client 0xa31750) keeps its speed along the ground, up and down slopes,
and ends at ground too steep to roll over. Everything else is the straight flight's. The heights come from the walking
map. Walls do not stop the grenade, in the original neither.

## Turned round and shot down

Andromeda's `RepulsionWave` turns enemy shots back and gives them to its own side: `SetLinearVelocity`,
`SetInitialDirection` (0xa0b120, which also counts up the "reflected" number that tells the client to look again),
`SetTeam`, and `ForceClientUpdate`. The shot's hits follow from its new team. SRS-42's `MissileTempestSupport` shoots
them down with `TriggerFalseCollision` (0xa03700): the shot ends where it is, as if it had met the ground.

## Thrown shots

`WaitForLobbedProjectile` as the client reads it (0xa091c0) and flies it (0xa30d60):

- Without "strikes ground only" the throw ends at the first creature it meets that its noun can hit (0xa2f990).
  With it, it flies over everyone.
- The first landing counts as a bounce, so a script's 4 are 3 more. Without a restitution it is 0.5. Each bounce goes
  on the same way for that share of the last distance and time. Only `Trapper_Grenade` bounces.
- With "stop bounce on creatures" a throw that met one lies still the next time it comes down (`LobArc::StopAtNextLanding`).

## Approximate or missing

- The server does not fly the weave (client 0xa2e770).
  The client does: the weave is SRS-42's rockets, and the server sends how far and which way (`PackWeave`).
- The client changes the length of each bounce by up to a tenth at random (0xa30d60). The server cannot know that and leaves it out.
- The fourth result of a lob is not sent. In the toss template it only reaches `ProjectileLanded`, which is empty there.
- The smallest mob radius (0.5) and the script tick time (0.05 seconds) are chosen values.
- Velocity reaches the client in an `ObjectUpdate` just after `ObjectCreate`. Darkspin puts it in the create packet, which would mean reordering the launch, since the effect needs the object to exist first.

## Script data worth knowing

`BoulderToss` has a `damageCoefficient` of 0, and the toss template only deals damage above 0, so it lands without hurting anything.

Basic attacks use the caster's weapon damage, so a test caster needs one. `Trapper_Grenade` and `VoodooTempestBasic` do nothing without it.
