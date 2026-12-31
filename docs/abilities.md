# Ability costs

What a hero's cast costs in mana and cooldown, and where each rule comes from. The code is
`AbilityCost` (`abilitycost.h`, the rules), `CastPayment` (`castpayment.h`, checking and paying
for one cast) and `Instance::PayForCast` (the reply to the client).

## Where the numbers come from

Each ability script sets these, usually as a table with one value per rank:

| Field | Meaning |
| --- | --- |
| `manaCost` | The base cost. A script can replace it with its own `GetManaCost`. |
| `manaCoefficient` | Extra mana per point of the ability's attribute. |
| `cooldown` | Seconds. |
| `cooldownType` | `nCooldownType.Manual` means the script pays later, with `nAbility.PayCooldownAndMana`. |

## Mana

Cost = `nAbility.GetManaCost(namespace, agent, rank)` + `manaCoefficient` × `GetAbilityAttributeValue`.

- `nAbility.GetManaCost` is the game's own function, from `lua/global.lua`. It uses the ability's
  `GetManaCost` if it has one, and its ranked `manaCost` otherwise.
- The coefficient part is added on top for every ability. The evidence is
  `ability_firetempest_active`, whose own `GetManaCost` subtracts that part again at the end,
  which only works out if the engine adds it back.
- The attribute is the ability's `scalingAttribute`, or the caster's primary attribute when it has
  none (`Object::GetAbilityAttributeValue`).
- In overdrive a cast is free (`modifier_overdrive` sets `costReduction` to 1).

There is no mana regeneration in the game data or the scripts: mana comes back from orbs (`OrbDrops`).
For testing, `TEST_FREE_MANA` set to 1 in `config.xml` makes every cast free.

## Cooldown

The client works cooldowns out itself (`Darkspore.exe` 0x9dfc70, behind its `ResetAbilityCooldown`),
and the server does the same (`AbilityCost`):

1. The ranked `cooldown`, randomly longer or shorter by up to the ranked `cooldownVariance` share of
   it. One roll picks how much, another picks longer or shorter. Only enemy abilities set a variance.
   A plain number instead of a list counts at rank 1 only (0xa0f750 fills one of the client's eight places), so above it
   the ability has no cooldown and its swing (`timetorelease`) sets the pace. A film of 3-2 shows it.
2. A basic attack's is divided by 1 + `AttackSpeedScale`, which never counts below -0.9.
   Any other's is multiplied by 1 - `CooldownScale`. Overdrive adds 0.4 to `CooldownScale`.
   A negative `CooldownScale` lengthens cooldowns.

Between two abilities a creature waits 500 ms (1000 in the arena; 0x9ddbe0, 0x9ddc30, 0x9dfdc0), hero and enemy alike. A
basic attack does not wait for it, and one marked `noGlobalCooldown` neither waits nor starts it.

A manual ability (`cooldownType`, 45 of them) pays when its script says so, at the hit. Its cooldown still counts from the
start of the cast (0x9e0360).

Scripts change running cooldowns with four functions. Each does what the client's does
(`CooldownTable`):

| Function | What it does |
|---|---|
| `ResetAbilityCooldown(agent, ability, target, rank)` | Starts the ability's full cooldown at that rank, from now |
| `AddCooldownTime(agent, ability, seconds)` | Moves the end of a cooldown the ability already has |
| `RemoveCooldownTime(agent, ability)` | Ends that cooldown now. Without an ability, ends every one |
| `ScaleCooldownTime(agent, scale, ability)` | Keeps `scale` of what is left of a running cooldown. Without an ability, of every one |

Each change is sent to the client as a cooldown update.

Still approximate:

- **A player's cooldown** may go through one more client step (0x9de410) that is not read yet.
- **The basic flag.** The client picks the attack speed rule by a flag on the ability; the server
  uses the `IsBasic` descriptor, which should be the same thing.
- **A refused cast** (still cooling down, or not enough mana) gets a reply with no cooldown and does
  not run. The client normally stops these itself, so this only happens around lag.
- **Abilities with no script** keep the old fixed reply: 500 ms, and 2000 ms for the squad ability.

## How long a cast holds its hero

Each cast holds its hero until its script lets go, and a hero who is held begins no other (0x9e0660). That time is the script's
`timetorelease`, or for an attack of several strikes the `release` of each: Blitz' five take 0.37, 0.4, 0.43, 0.37 and 0.8 s. The last
strike of a series is the long one with 12 heroes. A basic attack's is divided by attack speed + 1, like its cooldown (0x9e0ae0).

- **The client** gets it in the answer to its request (`timeImmobilized`), and asks for nothing else until then (0x4de940). While we sent 0
  there, only the cooldown held a basic attack up, and Blitz struck about a fifth too often.
- **The server** checks it as well (`Instance::GetHoldLeft`): the time, and whether the cast still runs, since a stun or a swap ends it.
- **Channels** give way to the next cast. Scripts that say more than 4 s (a charge says 100) hold for as long as they run, which we do not tell the client.

## Where a cast aims

A cast stores the place it aims at when it begins, and `nAbility.GetTargetPosition` gives that place to the end (0xa65210), even when the target
walks on. So a hero walks out of the Quadra's volley of four. Casters that turn after their target between two shots say so
(`trackBetweenShots`; the Quadra from rank 2).

## A click during a swing

The client sends a click up to 250 ms before the attack in progress ends, an ability up to a second (0x4df1f0), and plays it once that has ended on
its own clock. The server's answers to a basic attack:

- **The hero is still busy:** nothing yet; the request waits (`PendingCast`). This comes before the range, as in
  the client's own check (0x9e0660). An ability waits too when at most a second is missing, as there. With more
  missing it is refused.
- **The target is out of range:** "walk there first" (type 8). The client only takes it while it waits for an answer
  (0x4d64d0). Before that it is ignored, and if the target has come in range meanwhile the hero swings and stands
  frozen for 3 s, waiting. So the answer is repeated for a moment (`PursuitReminder`).
- **On arrival** the client sends the same click without a target; `CastPursuit` remembers whom it was for.
- **The button is let go** after more than 0.35 s: the client sends a cancel (0x44d3a0), often when the next swing has just begun,
  and plays that swing to its end. Only a cast whose script says `channelled` ends on it (`LetGoOfAttack`), the same flag by which
  the client lets one cast replace another early (0x4de940). What the hero walks to is kept too.

## Turning to the target

A cast first turns its caster to the target, or to the cursor without one (0x9e0c26), unless the script sets
`faceTargetOnCreate` to false. The default is true (0x9df672). Twenty-four abilities turn it off, among them one of the
Lightning Tempest's and the laser zone.

## Script functions

- `nAbility.PayCooldownAndMana()` pays for the running cast of a manual ability, once, and sends
  the cooldown to the client. For any other ability it does nothing, because that cast paid when it
  began. Three abilities call it without being manual (the lightning and missile tempests and the
  sleep mushroom); they pay at the cast instead of at their first shot, which is approximate.
- `nAbility.GetAbilityAttributeValue(agent, ability)` gives the attribute described above.
- The cooldown functions are under "Cooldown" above.
- `BindAgent` and `ReleaseAgent` mark the calling cast's agent as held by it, and
  `IsControlledByAbility(id)` reports that (`Darkspore.exe` 0xa65320, 0xa65360, 0xa653d0). The client
  reads no argument. Approximate: the server does not stop a bound agent's own actions, and the
  client's check reads the agent's controller type, which the server does not have.
- `IsAbilityRunning(instanceId)` looks for a running cast with that id.
- `GetAbilityNamespace(ability)` and `GetDescriptors(ability)` read the ability's script, found by
  its id or given as the script itself.
- `GetProperty(name)` gives the field of that name from the cast's ability script. The client reads
  the ability's definition, which can hold more than the script does.
- `GetAgentAttributeSnapshot()` gives the agent's attributes as they were when the cast began (`Darkspore.exe` 0x9e0ae0,
  0xa664d0), and `RetakeAgentSnapshot()` takes them again (0xa66630). The life drains raise `LifeSteal`, retake, and lower
  it before the first hit, so only the drain itself steals.
- A cast runs the ability's Activate step (`ability[nAbilityFns.Activate]`, or else `activate`) once,
  before its tick and in the same cast, unless `hasActivate` is false. Scripts keep what the tick
  needs there, such as Soul Ravager's shot count. Before this the server never ran it.
- A cast the player cancels (`CancelAction`) ends like one that finished: its Deactivate step runs,
  where scripts take off the stat changes they made, and its thread goes back to the pool. Before
  this, a cancel stopped the thread without ending the cast, so those changes stuck. A change a
  script undoes later in its own tick, rather than in Deactivate, still stays when the cast is cut.
- Each ability walks its own `animationSequence`, step by step for each object. Before this the step
  was shared by all of an object's abilities and ran past a shorter sequence.
- `nGameObject.GetObjectAngleRad(id, otherId)` (client 0xa0da40) is the turn from the object's facing
  to the other object about the up axis, from 0 to 2 pi; nothing when either is missing.
- `nGameObject.IsPet(id)`: the client has no such function and the original server's is not known.
  Here a pet is a creature that another creature owns, such as a summon; the melee and projectile
  templates then raise its damage by the owner's PetDamage.
- `nMathUtil.TransformVector(x, y, z, qx, qy, qz, qw)` rotates the vector by the quaternion, w last,
  as the client does (0xa0c0b0, whose helper 0x44be50 is the usual rotation matrix). The ability
  check tests it on a quarter turn.
- `nGameObject.GetCurrentSpeed(id)` is the length of the object's velocity, raised by its movement
  speed buff when it moves on its own, as in the client (0xa0b2c0).
- `nMathUtil.ClosestPointOnLine` (0xa0c570) and `DistanceToLine` (0xa0c490) take a point and the two ends of a stretch.
  The shadow boss's minions use them to stand between their master and its target.
- `nPhysics.DistanceToTerrain(x, y, z, dx, dy, dz, reach)` (0xa09830) is how far a beam gets before a wall or
  the ground, for the turrets of the Citadel boss. See [walls.md](walls.md).
- `nGameObject.HasAbilityWithDescriptor(id, bits)` (0xa03930) looks through the abilities of an NPC's gambits.
  `IsVaporized` is always false, as the server never marks a corpse so.
- `nThreadData.GetPrivateTable()` gives nothing until the script has called `CreatePrivateTable` (0x9ff350). Scripts ask
  that way whether to start their counters.
- `GetWarmupAnimation` is not in the client either, so its one script fails there too.
  `nAbilityFns.GetWarmupData` is the slot number 5 from GlobalDefinitions.lua; the contract lists it
  as missing by mistake.

## Lasting effects

`nGameObject.AddEffect` puts an effect on an object until it is removed. The client keeps 16 places per object for them
(object `+0xc8`, 20 bytes each):

- `AddEffect` (`0xa0b410`) takes the first free place and gives its number from 0, or -1 when all are taken. The effect is then not shown.
- `RemoveEffect` (`0xa01330`) frees the lowest place that holds the effect, `RemoveEffectIndex` (`0xa014d0`) the place asked for.
  Both let the effect fade out unless the script asks for a hard stop.
- On the wire (`objectFxIndex`) the places count from 1. The client ignores the removal of a place above 16 (`0x506d90`).

An effect that plays once (`nEvent.Notify`) has place 0 on the wire: none. See `EffectList`.

## Creatures from scripts

Pets, drones, summons, clones and boss adds come from `nObjectManager.CreateCreature`. It reads its
arguments the way the client's own version does (`Darkspore.exe` 0xa0aa00):

`CreateCreature(noun, creatureId, x, y, z, [value, dx, dy, dz, health])`

- `noun` is a noun name such as `NomadDrone.Noun`, or the id `nUtil.GetAsset` gives for one.
- `x, y, z` is where it appears. Its passive starts before the call returns: scripts look for it on the next line.
  Every client is told of the creature, and then of its modifiers, once the script has given it an owner and team.
- `dx, dy, dz` turns it to face that way. Which way the engine counts as forward is not known,
  so +Y is taken as forward (approximate, only how it looks).
- `health` is what it starts with, up to its maximum; without it, the maximum. Copies get what their maker has left.
- The return value is the new creature's id, or `kObjIDNone`. Scripts then give it an owner and team.

Not used yet:
- `creatureId`, which the client reads as a 64-bit number. Every hero script passes `"0"`.
- `value`, which the client only uses when it is not 0.

`nLocomotion.GetClosestSpawnPosition` gives the nearest ground (`navigation.md`). Approximate: the
game also looks for a spot that is free and big enough for the noun.


## Trigger volumes

Auras, charges, healing zones, thin ice and fire walls use trigger volumes: a shape that calls a
script when something touches it. About 30 of the game's scripts make them through `nObjectManager`:

| Function | Arguments |
|---|---|
| `AttachTriggerVolume` | object, radius, enter, exit, stay. The sphere moves with the object. |
| `CreateTriggerVolume` | x, y, z, radius, enter, exit, stay. |
| `CreateTriggerVolumeBox` | x, y, z, width, length, height, facing x, y, z, enter, exit, stay. |
| `DetachTriggerVolume` | object, volume. Ends the volume. |
| `DestroyTriggerVolume` | volume. |

Each one returns the volume's handle, and enter, exit and stay may each be left out.

A sphere that moves with an object touches everything on its way since the last tick (`TriggerArea::SweepTo`). A ghost's
charge covers 7 units a tick and stepped over 93 of 100 heroes who stood in its way. A teleport touches nothing between.

In the client a volume is a physics phantom, not a game object, so the server never sends one to a
client (`ScriptTriggerVolumes`). What the client does (`Darkspore.exe`):

- Enter runs once when an object starts touching the volume, exit once when it stops, and stay on
  each tick in between, but only when the script gave a stay function (0xa24f90, 0xa16810,
  0xa168a0, 0xa16960).
- Each one gets the volume's handle and the object's id (0xa15f00).
- Any object counts. The hero-only rules and "once only" are settings for triggers placed in a
  level, and scripts cannot set them (0xa16130, 0xa161d0).
- The true or false a callback returns only matters for those once-only triggers. A script volume
  ignores it, so an aura that turns a target down on the way in does not try again until the
  target leaves and comes back.
- Detaching or destroying a volume calls nothing: the client drops its functions first (0xa15d10).
- An object that leaves the world exits every volume it is in first (0xa270a0).
- The functions run in the script that made the volume, so they can still ask about its cast.

Approximate:
- A body is a sphere at the object's position, of half the width of its size class: 2.25 m for
  most bosses, 0.75 to 1 m for heroes. The physics used the creature's real collision shape.
  The footprint radius reaches the corner of that square, about 40% further, which let bosses
  touch volumes a metre early. Darkspin tests the centre point only, which would almost never
  meet the 0.1 m fire wall.
- The box sizes are half sizes, as physics box shapes take them. The firewall gives its scale as
  the length and 0.1 as the width and height.
- A volume skips the object it is attached to. The client's trigger code has no such check, so
  it would come from its physics, which cannot be read. Allies still count: an aura with no
  filter, such as the Zelem slow aura, slows them too, as its script asks.
- A volume goes when its object does. The client may keep it until the script detaches it.

## Jumps and slides

Charges, leaps, knockbacks and pulls move with `nLocomotion.JumpInDirection` and `SlideToPoint`,
then wait with `nThread.WaitForJumpComplete`. The client reads the jump as (`Darkspore.exe`
0xa09c50, 0xa15240):

`JumpInDirection(object, direction x, y, z, distance, speed, facing x, y, z, lowest, highest, range to highest)`

`SlideToPoint(object, x, y, z, speed)` is a jump to that point with no height.

The server builds a `JumpArc`, sends every client an `ObjectJump` packet so the client plays the
move itself, and moves its own copy of the object along the arc each tick without sending
positions. Both return true when the move starts. `WaitForJumpComplete` waits until it lands, and a
teleport or a stop ends a jump early.

The client walks every creature but the player's own hero to its partial goal, and a jump does not change that
goal. So the server sends the landing place as the new one along with the jump (`LocomotionDataUnreliableUpdate`,
0x539810, which sets both the goal and the partial goal). Without it a creature walks back after it lands.

Approximate:
- The height: it grows from the lowest to the highest as the distance reaches the range to the
  highest, on a parabola. The client's curve is not known; it only matters for where the server
  thinks the object is in the air.
- Before this, `JumpInDirection` read its direction as a position and teleported the object there.

## Who an area reaches

`nObjectManager.GetObjectsInRadius` (0xa10260) is what every area attack and cone asks for its victims.
The game keeps each object as one ball in a tree of balls (`SP_Simulator/GameWorld/SphereTree`, search 0x9f72c0):

- The ball sits at the object's position, its feet, and reaches the furthest corner of its body (server side
  0x9d8220): √(width² / 2 + height²) × scale for a size class, the furthest corner of its box for any other noun.
  That is 3.9 for a ravager, 2.5 for a small minion and 9.5 for a large boss.
- It is found when the two balls touch, so a tall creature is hit from well outside the attack's own radius.
- The attacker's body does not count, while a cast's range is counted from edge to edge (0x9de710). There a missing range at
  a higher rank is that of rank 1, a melee attack without any reaches 2, and any other without one reaches from anywhere. An enemy whose
  range equals its radius (`CitadelMinionMelee_Flamethrower`, 4 and 4) hits from the edge of its range only because of
  the victim's ball.
- A cone then keeps those within half its angle, by their position alone.

- **Along a line** (`GetObjectsAlongLine`, 0xa10eb0, 0x9f8080) the same balls count: whoever's ball the line crosses or
  starts in. The width a script gives is read and never used. A beam therefore hits a hero up to 3.9 beside it. That is
  what makes Arakna's twin laser hit whoever stands at his feet: its beams end 3 to each side of the target, and a film
  of 5-4 shows the damage before they swing in. The Corruptor's laser, laser walls and Cryos' lightning ask the same way.
- Shots are tested against bodies in the physics world instead (0xa2f990), see `projectiles.md`.

Not done: some objects take the size of their 3D model instead (0x9d7f50).

## Players, walking and recent damage

- A player id is the player's slot, 0 to 3. `nPlayer.GetPlayerIds()` lists the slots in use (scripts
  walk it from 0 to its length - 1), `GetTotalNumberOfPlayers()` counts them,
  `GetPlayerControlledObjectID(player)` gives the deployed hero and `GetPlayerControlledObjects()`
  all of them. `GetPlayerIdForObject(id)` gives the slot of the player that controls the object, or
  0 for any other object, as the client does (`Darkspore.exe` 0xa04910).
  `IsOverdriveActive(player)` is true while the player's Overdrive runs (see `overdrive.md`).
- `nPlayer.LockCamera(player)` and `UnlockCamera(player)` set the player's `mLockCamera` flag, which
  the client reads (client 0xa05020, 0xa05070). Quantum Blink locks it while it blinks.
- `nThread.WaitForNearGoal(id, distance, fraction, timeout, giveUpIfNotCloser)` (client 0xa08d40)
  waits until the object's walk comes within distance of its goal and gives true, or gives false
  when the object is gone or the timeout (seconds, none when below 0) runs out. `Locomotion`
  follows the walk and knows the ground distance left. The fraction and the give-up flag are not used.
- A player's own walk is followed step by step at its move speed (`StartPlayerWalk`), so a cast or a
  hit in the middle of a walk happens where the player sees the hero. The next command carries the
  client's position and corrects the rest. Four walks measured in game were off by 0.2 to 2 units.
- `nLocomotion.TeleportObject` (client 0xa09a90) breaks roots, stops the object, moves it and sends
  ObjectTeleport (0xa20110). Without that packet the client never showed a blink, such as Blitz's.
- Entangling Rush sometimes ends just out of reach and does no damage. That is the game's own rule: the
  charge has arrived 2.23 units from the enemy (`WaitForNearGoal`, client 0xa15940), and only hits
  within 2 (`hitGap`, `GetObjectDistance` 0xa0b5c0). It depends on where the last step lands.
- `nGameObject.GetRecentDamage(id, cap, seconds, includeAll)` (client 0xa03460, 0xa22cc0) adds up
  the damage the object took in the last seconds and stops at the cap. Like the client, the server
  keeps the last 1024 hits of the game (`RecentDamage`). The client leaves out some marked hits
  unless includeAll is true; what marks them is not known, so every hit counts.
- `nLocomotion.FindGoodMeleePosition(agent, target)` gives true and the spot touching the target on
  the agent's side (the two body radii apart). Approximate: the client picks it away from
  other creatures.
- `nGameObject.GetModifiedMoveSpeed(id)` is the move speed with modifiers, in or out of combat.
- `nLocomotion.GetTerrainHeight` gives the height of the nearest ground (`navigation.md`), where the
  client asks the terrain itself.
- With no obstacles or physics on the server yet: `nGameObject.SetNavCollision` does nothing, `nPhysics.IsDynamic`
  is false (creatures have no moving physics body in the client either), and `AddPhysicsForObject`,
  `RemovePhysicsForObject` and `SetObjectAsCollidable` do nothing.
- `nObjectManager.GetObjectsInRadius_SortedByFurthestDistance` is the nearest-first list turned
  around.
