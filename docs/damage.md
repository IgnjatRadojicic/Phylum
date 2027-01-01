# Damage

How one hit is worked out (`Object::TakeDamage`, with the rules in `HitRoll`). Basic weapon attacks
and script calls to `nGameObject.TakeDamage` both go through it.

## Order

1. **Immune.** If the target's `Immune` attribute is above 0, nothing happens. The client is told `Immune`.
2. **Dodge or resist.** Physical hits roll against the target's `PhysicalDefense`, energy hits against
   `EnergyDefense`. Damage over time (`IsDoT`) skips this step.
   - chance = min(defense / DefenseRatingPerPercent, cap × 100) %
   - DefenseRatingPerPercent is the `RatingConversion` value for the current level (10 at 1-1).
   - The cap is `DodgePercentCap` or `ResistPercentCap` from MagicNumbers (both 0.8).
   - The dodge cap does not hold for the incorporeal (Ghostform): they dodge every physical hit, as the ability's
     text says and a film of Wraith on 2-2 shows. Energy hits land, but shots pass and lasers leave them out
     (`Incorporeal` in the laser scripts).
   - A dodged or resisted hit does no damage. The client is told `Dodge` or `Resist`.
3. **Base damage.** A random value in the damage range, times the damage multiplier (never below 0).
4. **Critical.** `AutoCrit` always crits. Otherwise the chance is `CriticalRating / (perPercent × 100)`.
   - For heroes, perPercent is the level's rating table value.
   - For anything else, the rating is counted in whole percents.
   - A critical hit does `CriticalDamageBonus` (2 in MagicNumbers) plus the attacker's
     `CriticalDamageIncrease`, never less than ×1.
5. **Reductions.** Each one is a fraction from 0 to 1, and each takes its share of what is left:
   - `DamageReduction`, always
   - `PhysicalDamageReduction` or `EnergyDamageReduction`, by the hit's source
   - `AoEResistance`, for area hits (`IsAoE`)
6. **Soul Link.** A hero with `DistributeDamageAmongSquad` splits the damage evenly with the living heroes
   in reserve (`SquadSharing`). The other half is healing: what the hero has no room for goes to them in
   equal parts, times the attribute (0x9e5190). The client has no code for the damage; the ability's own
   text says it is shared. That a reserve keeps at least 1 health is our choice.
7. Health goes down, and the target dies at 0.

The Lua binding still returns `landed, damage, critical`. `landed` is false for a hit that was
dodged, resisted or stopped by immunity.

## Where the numbers come from

- **The client's stat tooltip** (`modifier_binarysentinel_passive`) shows dodge and resist percent
  with the step 2 formula. Ghostform turns a dodge percent into rating the other way around.
- **MagicNumbers.MagicNumbers.xml** holds the caps and the critical bonus.
- **The client** has `Dodge`, `Resist`, `Immune` and `Critical` combat flags.
- **Scripts** set the reductions as fractions: 0.15, 0.25 and 0.5, and 1 for a full physical shield.

## The attacker's side (from the client's tooltip)

The client works out the damage its ability tooltips show in `0x9e5b10`, called from the token
translator `0x43a9d0` once for the minimum token (t = 0, rounded to nearest) and once for the
maximum (t = 1, rounded up). That is the best record of the lost server's formula, so the server
uses the same steps (`AttackerDamage`):

1. **Weapon floor.** A basic attack that is not over time takes at least the weapon's minimum or
   maximum damage (character asset `+0xe8`, `+0xec`).
2. **Primary stat.** × (1 + (primary − `PrimaryAttributeIgnoreAmount`) × the ability's damage
   coefficient) (`0x9e4e60`). The ignored amount is MagicNumbers `+0x34`, the file's only integer, 8.
3. **Bonuses.** × the multiplier from `0x9e4f40`. It starts at 1, or for a basic attack at
   1 + (`PhysicalDefense` + `EnergyDefense`) × `DefenseBoostBasicDamage`. Then it adds `DamageBuff`,
   the damage type's `…TypeDamage` (not for Generic), `ProjectileDamageIncrease` (`IsProjectile`),
   `EnergyDamageBuff` (energy source), `AoEDamage` (`IsAoE`), and `DoTDamageDoneIncrease` (`IsDoT`)
   or else `DirectAttackDamagePercent`. For `IsPhysicalDamage` it adds `PhysicalDamageDoneIncrease`,
   plus `PhysicalDamageDoneByAbilityIncrease` when the hit is not basic. Energy works the same way.
   Then, for anything but a hero, × the level's `DamagePercentIncrease` (see Difficulty).
   A hero's summons count as the hero here: the client gives their values the player of their owner (0x9e31f5) and the owner's main
   attribute (0x9e3520), of which they have their own amount. So their hits and heals grow with it, their critical rating is converted
   like a hero's, and the level does nothing.
   Not for `IgnoreDifficulty`, which only thorns have: they throw back a share of a hit that was already that strong.
   The number of players still counts for them, as they lack `IgnorePlayerCount` (inferred).
4. **Direct attack.** + `DirectAttackDamage`, except for `IsDoT` and `IsHoT` (`0x9e4ef0`).
5. **AutoCrit.** × (`CriticalDamageIncrease` + `CriticalDamageBonus`, MagicNumbers `+0x30`). The
   tooltip only shows the AutoCrit case; the random critical roll is step 4 above.
6. Never below 0.

`0x9c0530` scales the tooltip down for a hero below the level (game modes 2 and 3 only, with ×0.25
in mode 3). It is left out, because the modes are not identified.

Bit 2 of the descriptors is `IsBasic`. Darkspin reads it as Resonance, and replaces step 3's
defense start value, so its numbers differ there and in the ignored amount (it uses −1).

## The victim's side

After the critical roll (`VictimDamage`), and before the reductions and shields:

1. **From behind.** Direct damage × (1 + the attacker's `BehindDirectDamageIncrease`) into the back, and `BehindOrSide…`
   also into a side. Skar's passive sets them. The sides are those of `HitReaction`.
2. **Weaknesses.** + `PhysicalDamageIncreaseFlat`, then × (1 + `PhysicalDamageIncrease`), or their energy twins. The
   debuffs called vulnerability set them on the victim.
3. **Type resistance.** × (1 − `LifeTypeResistance` and its four sisters), which elites can have.
4. **The hero's own type.** × 2 when an enemy hits a hero of its own genesis type. From the game's own texts ("They will
   deal DOUBLE damage"); the client marks such enemies with red arrows. A creature without a type (5) never counts.

Then shields take their part ([modifiers.md](./modifiers.md)).

**Stealing.** The attacker gains `LifeSteal` of what was dealt as health, and `ManaSteal` of it as power (`DamageSteal`).
An area attack's counts half (`LeechEffectivenessForAoE` in MagicNumbers; abilities and basic attacks have 1 there).
The attributes are those the attack was made with: some abilities raise them only for their own snapshot.

Approximate: the client has the names and the values, but not the code, so the order is ours.

## Difficulty

`DifficultyTuning` has one value for each level, 1 at 1-1:

- **Health** of anything but a hero × `HealthPercentIncrease`, 0.6 at 1-1 and 1.28 at 2-1 (`0x9e2d20`, `0x9e2430`).
- **How much a heal gives** (`Healing`, 0x9e5d10): a hero's grows with the main attribute times the heal's coefficient, then `HealIncrease` and a
  critical hit. Scripts that say nothing mean this; the sixth argument of `HealDamage` switches it off (0xa025c0). The dead only get health from
  what is meant to bring them back.
- **Healing** by anything but a hero × `DamagePercentIncrease`, 1 at 1-1 and 1.39 at 2-1 (`0x9e5d10`, `0x9e5a20`).
  That their damage uses it too is implied by its name. The damage roll did not ship.

Left out: more health with more players, and star mode (× 1.2 health and × 1.05 damage per star).

## Approximate

These are judgement calls. The client cannot settle them: it never reads the rating `Decrease`
values or the leech values from MagicNumbers, so the damage roll was server code that did not ship.
The attacker's side follows the tooltip, as above, which may differ from what the server rolled.

- The reductions multiply. They might add up instead, or have a cap.
- Damage over time is never dodged or resisted.
- `CriticalDamageIncrease` is added to the bonus, not multiplied.
- The attacker's side is applied to the range before the roll, so the minimum and maximum are each
  scaled as the tooltip scales its two tokens.
- A critical hit from a creature uses whole percents.
- `Deflect` is never sent.

## What the client is told

One CombatEvent for each hit or heal (`CombatEvent`, the client reads it in 0x4e2ca0):

- **The sign of the change** says what it was. Above zero is damage: a red number, and a red edge of the screen for the
  player's own hero. Below zero is a heal: a green number. A heal of zero is not sent (0x9e5d10).
- **The whole number** is the one drawn. For a heal it is the old health minus the new one, both cut to whole points,
  so it counts only what the bar gained.
- **Flags:** 1 damage, 2 heal, 4 the killing blow, 8 critical. A revival is a second event
  with 0x100 and no change.
- **The source** picks the sound of a hit on the player's own hero, by the attacker's kind. The client looks up
  the attacker's class without checking that it has one (0x4e3549), so a root, a trap or another prop must not be named:
  it crashes the game. `CombatSourceFor` gives 0 for those.

## Hero stats

The client works out a hero's stats as class base + primary stat × the MagicNumbers per-point value
(`Darkspore.exe` 0x9e2580). The server does the same (`StatShares`):

| Attribute | Adds |
|---|---|
| MaxHealth | Strength × HealthPerPointofStrength (5) |
| MaxMana | Mind × ManaPerPointofMind (1) |
| PhysicalDefense | Dexterity × PhysicalDefensePerPointofDexterity (6) |
| EnergyDefense | Mind × EnergyDefensePerPointofMind (6) |
| CriticalRating | Dexterity × CritRatingPerPointofDexterity (4) |

The class base comes from the hero's ClassAttributes file. A change to Strength, Dexterity or Mind,
such as a buff, works the shares out again, as the client does each time it reads a stat.
The weapon's damage range comes from the hero's playerclass file.

Not done yet:
- Part stats. Parts carry them in their prefix and suffix, but the server cannot equip parts yet,
  and every stored part has none.
- The client then caps a stat at the class file's `max` value times a scale (0x9e2020) and at a
  per-attribute table (0x1165128). Most classes set no `max`, so this is left out for now.
- Mobs keep their class values as they are. The client's rule does not check for heroes, but mob
  stats also scale with level and difficulty, which is Stage 2.
- Darkspin uses (Strength − 10) × 5 for health. The client code reads Strength × 5, which is what
  the server uses.

## Being hit

- **The hero** needs nothing more than the combat event: the client shows the number, shakes the screen and plays a light, medium or heavy sound by the share of health lost: any, 3%, 6% (0x4e2ca0). Flag 0x200 leaves the sound out. Thorns set it (`HitReactNone`).
- **Everyone flinches**, over what they are doing. The game has twelve such animations, front, back, left and right, each light, medium and heavy. The client never picks one, so the server did.
- `HitReaction` picks: front up to `SideDamageAngle` (45°) from where the victim looks, back from `BehindDamageAngle` (135°), a side between.
- The older `hitreact_*` modifiers play one fixed animation and nothing starts them.

Approximate: the strengths use the shares of the hero's sounds, and damage over time flinches too, since only thorns are marked as not doing so.

## Death

- **The last hit** is kept as the flags scripts ask for (`GetHitDescriptors`: critical, source, type, area, over time). `HitDescription` makes them.
- **The animation** follows from it (0xa018d0): the ordinary death, or after a critical hit the one for physical damage or for the damage type. What a creature lacks falls back to its plain `Death`.
- **A dead creature** runs the game's own `nBehavior_Death`, once any cast marked `finishOnDeath` is over (0xa21160). The body lies for 10 s, dissolves for 5 and is deleted. After a critical hit it is gone after 3, and until then nothing can repair or revive it. Bosses always lie the full time.
- **A death of its own.** Who has a `deathAbility` (Nashira, Orcus, Merak, the Corruptor, robots that detonate) runs that first, and it takes the body away: Orcus after 20.5 s, Merak after 25. Only when it is over, and the body still there, does `nBehavior_Death` begin. A film of 3-4 shows it.
- **Repair.** A Reparatron brings back robots that died without a critical hit. A corpse has a timer (`Object::SetDeathTimer`, 0x9d9030), which its death behaviour starts and a repair starts again. A minion gets up with the second repair, at 60% health; any other kind once its stack of six is full (`BeingRepairedModifier`).

Approximate:
- Heroes and things that are not creatures do not run that behavior; their animation comes at once and they stay.
- No hit counts as knockback, so those variants never show. What decided it was only on EA's servers.

## More players, stronger enemies

`PartyStrength` holds EA's numbers, from the tuning file 0x3B01D7F6 in `ServerData.package`. The client picks one by the number of
players in the match:

| Players | 1 | 2 | 3 | 4 | Property |
| --- | --- | --- | --- | --- | --- |
| Health, shares added | 0 | 1 | 2 | 3 | 0xE9EB96D1 |
| Damage and healing, times | 1 | 1.4 | 1.8 | 2.2 | 0xDD13D570 |

- **Health** (read in the client, 0x9e2d20): times 1 + share x the enemy's `playerCountHealthScale`. That is 1 for nearly all, and 0 for
  what only stands there to be broken. It is set when the enemy comes, and stays when a player leaves.
- **Healing** by anything but a hero (read in the client, 0x9e5d10): times the second row.
- **Damage** by anything but a hero: times the second row too, unless the attack says `IgnorePlayerCount`. That part is inferred: damage was
  worked out on EA's servers only, but the scripts' `IgnorePlayerCount` has no other use.
- Not used yet: a third list by the same count, 1, 1.1, 1.2, 1.3 (0x4D2AB06F). The client loads it and never reads it.
