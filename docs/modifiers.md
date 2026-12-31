# How modifiers work

What we learned from the game's scripts, the client and the [darkspin](https://github.com/darkspinnet/darkspin) project.

A modifier is any effect that sits on an object for a while: a slow, a stun, a damage over time, a passive. Modifiers are scripts, built the same way as abilities.

## Who does what

| Part | Job |
| --- | --- |
| `AttributeStack` | Combines the changes on one object's attributes |
| `ModifierManager` | Decides what a request does, and when a modifier ends. Knows nothing about scripts or packets |
| `ModifierSystem` | Turns those decisions into script calls, attribute changes and packets |
| `scriptapi.cpp` | Translates the `nModifier` and `nAttribute` calls |
| `ModifierCheck` | Runs real modifier scripts in `verify.ps1`, and writes `script-modifier.txt` |

## A modifier's life

1. A script calls `nModifier.RequestModifier(agent, initiator, id, snapshot, rank, ...)`. Anything after the rank comes back through `GetFloatProperty`, numbered from zero. Most scripts leave the rank out: it is then the rank of the ability or modifier that asks (0xa65600, field +0x30, the one `GetRank` reads).
2. `CanUseModifier(agent, initiator, rank)` can refuse it. So can the server, if the agent is being deleted, or if resistance cuts a timed modifier to zero.
3. The activation type decides what happens, as the table below shows.
4. A new modifier gets its own thread, which runs `activate`, then `tick`. Most ticks call `nThread.WaitForever`.
5. When its time is up, or something marks it, the thread stops, `deactivate` runs, and any attribute changes it still holds come off.

`nModifier.MarkForDelete` ends a modifier at once, as in the client (0xa65800 → 0x9e12d0 → 0x9e11f0). Only one that is ending itself waits for the next update.

Modifiers are numbered from 0x40000001, far above every object. The game's `RandomTeleport` ends with
`nGameObject.MarkForDelete(nModifier.GetModifierInstanceID())`, a modifier's number given to the function that deletes
objects. In the client such a number finds nothing: it holds a slot and a serial (0x7b7cc0), and two kinds hardly ever share both.
When both of ours counted from 1, each of these teleports deleted the object with the same number, security teleporters included.

The functions can be set by name or by their `nAbilityFns` number, and scripts add them after registering, so they are looked up when the modifier runs.

| Activation type | A second request |
| --- | --- |
| `Default` | Runs beside the first |
| `Unique` | Replaces it |
| `CasterUnique` | Replaces the one from the same caster |
| `CasterUniqueIrreplaceable` | Refused if the same caster has one |
| `UniqueIrreplaceable` | Refused |
| `Stacks` | Sends the script a `StackModifier` event |
| `StacksAndCasterUnique` | The same, per caster |
| `UniqueResets` | Starts its time again |

Stacking scripts count for themselves: their handler calls `IncrementStackCount` and `ResetDuration`, and returns true. If no handler says so, the server does both.

## Attributes

`nAttribute.AddAttributeModifier(id, attribute, value, operation)` gives back a handle. Inside a modifier the change ends with the modifier, which `AutoDestructSpeedModifier` relies on.

| Operation | Value | Used for |
| --- | --- | --- |
| `kAdd` | 1 | The default |
| `kPercentChange` | 2 | Stats such as `MaxHealth` |
| `kClamp` | 3 | A limit, such as the tunnel teleporter's walk speed |
| `kAddBest` | 4 | Only the best one counts, and none below 0 |
| `kPercentChangeBest` | 5 | Only the best one counts, and none below 0 |

They are worked out in the client's order (0x9e2680): ((base + adds) × (1 + percents) + best add) × (1 + best percent),
then the lowest clamp.

**Limits** (`AttributeLimits`; the client's 0x9e2e70, numbers from EA's tuning file 0x3b01d7f6). They hold for the final
value, whatever it comes from:

| Attribute | Limit |
| --- | --- |
| `AttackSpeedScale` | 1.5 at most |
| `CooldownScale` | 0.5 at most |
| `ChannelTimeDecrease` | 0.75 at most |
| `BodyScale` | 0.5 at most, but not for ordinary enemies |
| `DamageReduction`, `PhysicalDamageReduction` | 1 at most |
| `PhysicalDamageIncrease`, the two for hits from behind or the side | 0 at least |
| `MovementSpeedBuff` | 1 at most from class and gear; what modifiers add has no limit |

## In combat

Everybody has two walking speeds in its class data, one calm and one in combat, and the client picks by the flag
`mbInCombat` (0x9e49d0). Most enemies are faster in combat (a Zelem melee minion 5 and 6.5), most heroes a little slower (8.25
and 7.5, or 8 and 6.5). The flag also ends in the hero's victory pose (0x4d9710), and the number beside it,
`mNumAttackers`, drives the fight music (0x4e64d0).

Only the server set them, so the moment is our reading, the same as Darkspin's for heroes: an enemy is in combat from its
first reaction to someone until it has nobody left, a hero while an enemy is after it (`AI::IsFighting`, `FightWatch`).

**Script attribute numbers are not `AttributeType` values.** Scripts use the game's original order, which `OriginalAttributes` matches. `AttributeType` leaves out four attributes the client does not see, so numbers from 74 upwards differ. Everything from a script goes through `AttributeFromScript`.

## Packets

All fields are little endian, after the packet id.

| Packet | Fields |
| --- | --- |
| `ModifierCreated` (0xA2) | object u32, modifier id u32, instance u32, duration ms u32, overdrive u32, stacks u32, start ms u64, NPC affix asset u32, bound u8 |
| `ModifierUpdated` (0xA3) | object u32, instance u32, start ms u64 (all bits set keeps the old one), stacks u32, bound u8 |
| `ModifierDeleted` (0xA4) | object u32, instance u32 |

Bound means the modifier blocks actions, not only movement.

## Script data worth knowing

- `IsChainGame` means the campaign, as opposed to the arena. Immunities such as `ImmuneToSlow` only refuse a modifier in a chain game, so the adapter answers true.
- The five hashed files in `lua/` are libraries no script can require by name, so they load at startup. `AutoDestructSpeedModifier` is in one.
- Not every modifier is required by an ability, so the whole `Modifiers` folder loads at startup.
- A handler takes one argument and uses it as the event, so it gets a table that also reads and writes as the modifier.
- A script lists the events it wants in `handledEvents`, a bit mask of `nAbilityEventFlags`. Stacking reaches the handler without it, as before.

## Lua traps

- A `sol::table` remembers the thread it came from. Anything that outlives the call must be a `sol::main_table`, or releasing it touches a thread that is gone.
- A pooled thread can be reused or deleted. Keep the ticket from `TrackThread`, not the pointer.
- The ability self-check turns waits into stubs, so a looping tick would never end there. `RequestModifier` is a stub in that test, and `ModifierCheck` covers modifiers.

## Approximate or missing

- The order operations combine in is our best reading. The game's files name them, but the rule lived on EA's server: `(base + adds + best add) * (1 + percents + best percent)`, then the lowest clamp.
- What each activation type does comes from its name.
- Which debuffs count as crowd control, and which are bound, is chosen from their names. An `Aura` is never bound:
  `Loot_ShockField` is marked as a shock for what it does to attackers, and a bound hero's abilities go dark.
- Refusing a fully resisted modifier is our choice, and the scripts do not show what EA's server did. A script with no duration still lasts until something removes it.
- Durations too long for the packet stop at the largest signed 32 bit value, about 24.8 days, because we do not know if the client reads the field as signed. Cinematic modifiers use 100000000 seconds to mean forever, and what the client shows for that has not been checked.
- Child threads started with `CreateThreadForObject` end with their modifier. Ones started with plain `nThread.Create` do not, and no modifier script does that.
- Durations follow the client's order, which darkspin recovered. Which object supplies each attribute is chosen: the caster for `BuffDuration`, the target for the others.
- **Controls wear off** (`ControlFatigue`). When a player's hero holds the same target again within 15 s of the last control that landed, the second lasts half its time, the third a quarter, and a fourth is refused with "Immune" above the target. Stun, fear, banish, sleep and shock count together; root, silence and taunt count together; a slow never counts. What enemies do to heroes does not wear off (0x9de030, 0x9de090, 0x9de170, 0x9e04e0).
- `TookDamage` and `DealtDamage` reach scripts (`DamageEvents`). Their data slots are read from how 134 script call sites use them, not from the engine: GUID 1 the other side, Float 2 the amount, Int 3 the descriptors, Int 4 the damage type, Int 5 the damage source, GUID 6 the modifier that did it, GUID 7 the ability. GUID 2, which one script reads for `DealtDamage`, is unknown and stays 0. Hits from scripts leave GUID 6 and 7 at 0, because `TakeDamage` is not told who dealt them.
- A hit dealt while damage events are handled raises none of its own, so two thorns effects cannot hit each other back forever. The game's own rule is unknown.
- `UsedAbility`, `NearbyDeath` and `Dodged` reach scripts too (`ActionEvents`, `DamageEvents`), with slots read from their scripts:
  - `UsedAbility` goes to the caster when a player or an enemy starts an ability, with Int 2 the ability's descriptors. Stealth ends on it, the loot boosts and the Fire Ravager passive count it. Abilities a script starts (a charge's hit, a pet's attack) do not raise it.
  - `NearbyDeath` goes to every object within 20 m of a death, the dead one too, before its modifiers end: GUID 1 the one that died, Float 2 how far each was. The radius is a guess: 20 m is the distance `modifier_arborealmight` checks.
  - `Dodged` goes to the one who dodged: GUID 1 itself, GUID 2 the attacker (the ghost sentinel's Ghostform drains the attacker). A dodged hit raises no damage events.
- `NearbyDamage` goes to every object within 20 m of a hit: GUID 2 the attacker, which is all its one script reads (Seraph-XS's stealth ends with its own hit). The radius is the guess of `NearbyDeath`.
- `ModifierInstanceAdded` goes to an agent that got a modifier, once that has started. The Citadel shielder's shield goes when its agent is now stunned, silenced or banished.
- `CrystalBonus` (GUID 1 the catalyst modifier, Float 2 its bonus) comes from the catalysts in the grid (`CrystalEffects`). `StartedNewAction` is in `docs/events.md`.
- `Default` deactivation keeps a modifier through death until its time is up or its object is destroyed.
- Overdrive and the NPC affix asset are always 0.
- Attribute numbers from 74 upwards have not been confirmed on the wire.
- Slows reach the client as attribute changes. Whether it moves heroes slower has not been checked in the game.
- `script-modifier.txt` lists the scripts that fail. Most need engine functions outside modifiers, such as `AttachTriggerVolume`, or properties the check does not pass.

## Who controls the agent

A stun, a fear or a knockback takes a creature over. Read from the client (0x9dee90, 0x9e16c0, 0x9ffa90).

- **The controller** is one of the modifiers that hold the agent: those with `requiresAgent` from the start, others from `BindAgent` until `ReleaseAgent` (instance +0x2c). It is the highest `modifierPriority`, and on a tie the latest. `ModifierManager::GetController`.
- **Taking control** ends every modifier marked `deactivateOnInterrupt` that has no higher priority (mostly knockbacks). One marked so is refused while a stronger one controls the agent.
- **Only the controller's tick can move the agent.** For any other modifier's tick the walks, jumps and `Stop` return false and do nothing, and `WaitForNearGoal` gives up. `WaitForControlOfAgent` then waits for its turn, so a fear goes on after a knockback. Abilities, Activate and Deactivate are not held back.
- **A controlled creature has no will of its own.** Its AI puts this right after death and before all else (0xa20e70): it leaves its idle, and a cast whose ability has `requiresAgent` ends. It also stops walking (`Locomotion::StopWalking`; a judgement call: EA's shield of the Invincitron plays its poses on the spot but has no `Stop`). A walk that a stronger modifier leads goes on.
- **Free again, it chooses after 250 ms**, our usual time between two choices (a judgement call: the client's AI does not choose there). The Citadel's enemies queue to charge a friend, and each charge is a stun. A friend that chose at once began its discharge between two charges, and the second ended it.

- **Who dies in the air lands first.** Every knockback, pull and lift says `finishOnDeath`, and so do the resurrections. Such a one goes on with the dead,
  and only when it has let go does the death behavior run (`ModifierManager::HoldsTheDead`, `AI::LieDead`). Judgement call: the client has the flag
  (+0x152) but not the order. EA's `nBehavior_Death` stops every movement at once, so run any earlier the flag would mean nothing. An enemy killed in
  Gravity Storm lay down, was slammed after that and then stood up again as a corpse.
- **A controlled hero does not walk.** The client still sends the player's orders, but its hero stands, so the server leaves them out too. It had walked up to 9 away from where the player saw the hero.

Not done: a hero's own cast does not end this way.

## Shields

A modifier's script can answer for a hit on its agent. The client has the names (0x9da000) but not the calls, so the
contract is read from the scripts that have them:

| Function | Asked | Answer | Used by |
|---|---|---|---|
| `ImmuneToDamage(type, descriptors, x, y, z)` | before the roll | true: the hit does nothing, "Immune" | a nomad with its drone, the omni shield, the Shielder's front |
| `AbsorbDamage(damage, x, y, z)` | after all reductions | the damage that is left | the elite traits Shielded and Carapace, the citadel's shield, the shielded sentinel, the mana shield item |

- x, y, z points **towards the attacker**: the Shielder blocks it when it goes with its own facing, but not when it comes
  steeply from above.
- Approximate: which numbers the first two arguments of `ImmuneToDamage` are, since no script reads them.
- What a shield took goes to the client as the event's absorbed amount. Scripts hear `TookDamage` even if nothing is left.

## What keeps a modifier off

As in the client (0x9e16c0): `ImmuneToDebuffs` above 0 refuses every debuff, and `Surefooted` is the chance to refuse a
slow or a root. `RejectModifiers` (charging enemies, a banished hero) refuses every modifier whose script does not
set `rejectable` to false, which only the one for going back to the ship does (the default is true, 0x9df6a6). Everything else that refuses is in the script's own `CanUseModifier`.
