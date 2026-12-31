# The spawn director

Fills a level with enemies as the heroes come to them. `EnemySpawner` runs it, `EnemyRoster` chooses the kinds, `EnemyDirector` decides what a spawn point gives, `EnemyGroup` fills a group, `SpawnPoints` keeps the places. `LevelEncounters` runs the hordes and what goes with them.

## Where it comes from

- **The client still has much of it**: the roster (0x9fc150, 0x9fc430), filling a group (0x9fd660, 0x9fba70), placing one enemy (0x9fb180), the horde group (0x9fdd50).
- **When** a point gives enemies was only on EA's servers. Their settings do ship, in the tuning file 0x3B01D7F6 of `ServerData.package`.
- **The settings' names** are not in the game, but a property's id is the hash of its name (FNV, lower case). The names in `directortuning.h` were found by hashing likely words until they matched, and each fits its value and its neighbours. `wandererFirstSpawnChance`, 0.18, is 0xE05BBC10, for example.
- What an enemy costs is `challengeValue` in its NonPlayerClass. The installer's parser leaves it out; `scripts/challenge_values.py` writes it, and the rank (1 to 3) an enemy casts its abilities at, where the parser put the NPC type.
- 35 enemies with elite ids, the ranged one of 1-1 among them, are cut off by that parser and come out as no creatures. `scripts/elite_nouns.py` mends them.

## Kinds

One run uses 3 kinds of minion and 3 of special, which the client shows on the mission screen. Each comes from the level's own config, the planet's or the creature type's (`primaryType`, and `secondaryType` from difficulty 25). Three sections, A to C, each use 2 of the minions and 1 or 2 of the specials. Every point says which section it is in (`sectionType`), and a horde is in that of the nearest wanderer point.

## Points

A point counts once, when a hero comes within 50 (`directorSpawnRadius`). A spike that touches the area of a horde or of the boss is left out, and with it every point of its marker set (0x9fd490, 0x9fae10).

| Point | Gives |
| --- | --- |
| Wanderer | At 18%, then 25% until one comes: one minion, and in 1 of 5 cases two to four. 1 in 100 is a special |
| Spike | A group for 80 challenge points, for 40, or none |

A group's cost is the sum of its members' challenge, times 1 + 0.2 for every member before the last. It has at most 15. Up to 0, 1, 2 or any number of specials come first (30%, 50%, 15%, 5%); after 4 minions the next section's join, after 8 all.

A spike is big, half as big or skipped by the last two and by whether the squad does well: 60% health or more (`directorDoingWellPercent`). Doing well, it is never skipped.

## Elites

`EliteTuning`, `EliteDraw` and `EnemySpawner::MakeElite`, after the client's director (0x9fe7d0).

- **When.** Each enemy that comes rolls once. The chance is in `EliteNPCGlobals`, by difficulty: a minion's goes from 0.2% on 2-1 to 15% on 18-4, a special's from 2% on 4-1 to 35%. Below difficulty 5 (minions) and 13 (specials) there are none.
- **Instead of a special.** From 4-1 on, 2% of the specials do not come and an elite minion does (`eliteReplaceSpecialChance`).
- **What it is.** `EliteCreateModifier` makes it bigger and stronger: a minion has 400% more health and 150% more damage, a special 75% and 50%. On top come one to four affixes, such as Swift or Spiky, as many as the table says.
- **Where it walks.** Where it could before it grew (see `navigation.md`).

## Hordes

A level's markers say what happens where. `MarkerComponents` reads what they carry, `LevelTrigger` decides when one goes off, `LevelEvents` passes on what it announces, `HordeWaves` counts the waves. For the first horde of 1-1:

1. A hero comes into the trigger `HordeTrigger_OnEnterPlayer`. It announces "horde triggered". A place does this once: some of these triggers are not marked `triggerOnceOnly`, and heroes thrown out and back in would bring horde upon horde. The rule itself ran on EA's servers.
2. Its spawn points register, the doors close, and the gate teleporters outside them open. Those throw a hero who was shut out back in, with the game's own `modifier_horde_gate_teleporter`.
3. The waves come. The table says 4 on levels 1 to 4, 5 up to 36, 6 up to 60, then 7. In the horde with the captain the first is a group for 150 challenge points and each later one for 21 more (`hordeBossChallenge`, `hordeBossChallengeRamp`); on the way each is for 150, unless the trigger says otherwise.
4. When the last is dead, "horde complete" opens the doors.

- **The group** (0x9fdd50) is filled like a spike's, from kinds that say `hordeLegal`. Minions: after 7 a neighbouring section's join, after 13 all. Specials: 20% as many as the difficulty allows (2 below 9, 3 below 21, 4 below 33), 5% two, 35% one. A section without a kind for hordes takes any of the level's, and if there is none, those not meant for one (0x9fdcc0).
- **The number of waves** is the table `HordeDifficultyWave`, which the installer's parser calls `DamagePercentIncrease`. Footage shows a horde on the way having one or two fewer.
- **The next wave** comes 1.8 s after the last one is dead, by footage (1.6 to 2 s). Each is announced with "Horde incoming!", the end with "Horde defeated!".
- **A trigger** (0xa16130, 0xa161d0, 0xa16f40) counts each hero, the first one in, or all together, maybe after some seconds inside, maybe only once. A box is given in full sizes and turns with its marker.
- **When.** Each of the 24 levels has one set without a horde beside two or three with one, and the layout seed picks: a horde in about
  half of the runs. Until everybody in the party has finished 1-2 only seeds without one are rolled (`Instance::RollLayout`,
  `HordesOnTheWayAfter`): the game's film between 1-2 and 1-3 introduces the Mutation Agents (03, 14:06 to 14:39). EA's own rule is not
  known. In the films of a first campaign 2-1 has the first (06, 2:02); that 1-3 and 1-4 have none happens by chance one time in five. Darkspin lets the host choose, first from 2-3 on and later from 1-4.
- **The Mutation Agent** comes with the last wave of a horde on the way, and the horde is over only when it is dead, too. Read off the
  name in the films of 2-1 (3:03), 2-3 (10:32) and 4-2 (4:34). It rolls about, hurts who is near, and its beam turns one ally at a
  time into an elite, all by EA's scripts (`MutationBeam`, `Elite_Transform_Modifier`). The elite gets its trait from
  `EnemySpawner::GiveEliteTraits`, as those of the director do. The horde with the captain has none.

## Teleporters

Many levels lie in parts that no walk joins. Three kinds of marker take a hero across:

- **Security teleporters** (zelems, and the way to every boss). They work by their own passive, `SecurityTeleporterPassive`, and are shut while an enemy is within 20. An enemy that still waits unseen does not count (`InvisibleToSecurityTeleporters`, from `nBehavior_Invisible`).
- **Tunnels** (`TunnelTeleporter_OnEnter`, 0xa1c820) on 1-3, 3-2, 4-1, 4-2, 4-4, 5-3 and 6-2. The hero walks in at one cave and out at another, by `TunnelTeleporterModifier`. It is told the exit, the entrance, and how both are turned, in radians.
- **Plain teleporters** (`Teleporter_OnEnter`, 0xa1c740) on 6-3 and 6-4, by `TeleporterModifier`, which is told only where to.

The last two are triggers like any other. `TeleporterRoute` says which modifier each kind asks for, the horde gates included. The client also lets a player's summons set them off; here only heroes do, and summons follow their hero.

## Between attacks

What an enemy does between its attacks is its `combatIdle`: circle (`nBehavior_Strafe` and others), flee, wander or stand. About 45 kinds
have one. The client chooses the first of these that applies: dying (0xa21160), attacking (0xa21990), following (0xa20f10), then this
(0xa21e20), and nothing else counts, not even how close a hero is. So does `AI::Think` (`MovesBetweenAttacks`). A hero's summons are the
exception: theirs is to follow, and they stay in the fight instead.

- In the film of 3-4 (9:10 to 9:21) a Mending Tanglid moves all the time a few steps from the hero, attacks in between, heals itself and
  falls after 11 seconds. In ours, hit by somebody who follows it with the button held, it falls after 4 to 13.
- So does a Necrotic Leech (`nBehavior_Strafe`) in that of 5-1 (2:09 to 2:17): it walks past the hero and then up and down beside it. An
  Undermind (`nBehavior_FleeFacing`) in that of 4-1 (16:17 to 16:29) backs away between its attacks.
- Two Mending Tanglids heal each other, 30 health every 10 seconds each. Whoever deals less than that never gets them down. The test player at 4
  pictures a second did, and took minutes: judge such fights with drawing off (`nodraw.py`).

## Trees and their roots

Nocturna's burning roots hurt who stands by them (their passive, `TreeRootPassive`). A tree's marker has a `deathEvent`,
and its roots listen for it with the script function `nLevelObject.OnTreeDeath`: they die down and stop hurting. A
listener's function is either `callback`, one of the engine's, or `luaCallback`, one of a script. 246 listeners use this
one, and no other script function is used.

## The end of a level

`EnemySpawner::SpawnLeader`, `LevelEncounters::StartBossFight`, `Object::MakeElite`.

- **Who.** A level names a captain for each range of difficulty (`levelConfig`, `captain`): 1-1 has Illust the Accelerator. A planet names its boss, such as Polaris for Zelem's Nexus, for the last level of each world.
- **When.** The boss's spawn point is a trigger itself (the marker's noun is `SpawnPoint_DirectorBoss`; its event is called differently from level to level, and 1-1, 1-3 and 2-1 name no function). The horde points around it listen to the same event: a captain has a whole horde and comes with its last wave but one. All 18 films of a level with a captain show it, with 4 waves in the first world and 5 after. The last wave comes when the one before is dead, whether he lives or not, and only with him and all waves dead does "Horde defeated!" come, the clock stop and the level count as won (2-1: he falls at 10:52, the last wave comes at 10:56, the end at 11:22).
- **What makes a captain.** `CaptainCreateModifier` calls `nGameObject.MakeElite` and adds `CaptainModifier`. With `EliteModifier` that is +400% health; both raise damage, and the captain's class names its affixes (Illust: Swift and its aura).
- **The client** hears of it through DirectorState (see "Music").

- **The entrance.** A planet's boss appears unseen (`preAggroIdle` is `nBehavior_Invisible`) when its point goes off, and waits until a hero is within its `aggroRange`: 20, for Polaris and the Corruptor 30. A film of 1-4 shows its name 3 s before the cinema bars, which come when the hero is near. Then it plays its own first ability (`ability_firstaggro_*`): cinema bars, the camera on the boss, its name. `nGameSimulator.StartCinematic` sends CinematicMsgs: 8 bytes of milliseconds, the place, and a radius.
- **The mask.** A planet's boss leaves its mask in the arena, which nobody can pick up (films of 2-4, 3-4, 4-4, 5-4 and 6-4). It is an effect, `bossmask_nocturna` and so on, that the client starts from the death animation. Those of Arakna and Merak do not name theirs in 5.3.0.103, so the server starts it with the boss's items (`BossMask`), when it falls in the films.
- **Another boss.** `nGameDirector.SetBossId` changes who has to die, and with nobody named the fight goes on. The Scaldron boss uses it between its two forms.
- **Portals** (6-4). The last boss builds an `EnemyPortal` at each marker of type `BossPortal`, and with every fifth of its health lost they open. Each asks `nGameDirector.ActivateMinionSpawn` or `ActivateSpecialSpawn` for enemies from a level list, that of the element the boss has just taken (`Nocturna.LevelConfig` and so on), at the level's difficulty.
- **Between its forms** (6-4). The first form leaves an unseen object (`ScaldronBoss_Stage1DeathJob`) that waits until the players have destroyed the portals, or 120 s, and then makes the second. Portals can be aimed at and hit like creatures. The second form leaves `ScaldronBoss_Stage2DeathJob`, but only when a hit brings it to nothing (its `TookDamage` event). That one is named the boss, kills the helpers and portals one by one, then itself, and so ends the fight.

## Music

The client chooses the music by what DirectorState says, and by how many enemies are after the hero (0x4e64d0). What it does with that is in EA's own
music program, a readable text (Pure Data) in `Audio.package`, type 0x617715D9. `DirectorState` follows it:

| What we send | The program's name | What it plays |
|---|---|---|
| `mbHordeSpawned` | `fightevent` | The planet's fight track, with a sting at the start and one at the end |
| `mActiveHordeWaves` | `hordewave` | A sting for each new wave; 0 is "horde over" |
| `mbCaptainSpawned` | `bosshordeactive` | A track of its own in place of the fight music, while the captain is up |
| `mbBossSpawned` | `bossfight` | The boss theme, for a planet's boss only |
| `mbBossComplete` | `bossdead` | Ends the boss theme |

**A crowd is enough for fight music.** The program works with the number of enemies after the hero (`mNumAttackers`, `fightIntensity`) plus 100 for a horde. The
fight track is silent below 5, full from 8 and takes 9 seconds to fade. In the film of 1-1 it comes and goes that way from 7:19 to 10:00, without a horde.
Heard in ours too, with 13 enemies on the hero. "Only Hordes get fight music" is a comment in the program that no longer holds.

How we know when: a program searched EA's tracks in the sound of the films and of our own game. In films of 1-1 and 1-2 the captain's track begins with
him, and after his death the fight music comes back until the horde is over. In the tutorial its own track goes on through the last horde to the end. We
had called every won level a boss fight, so the tutorial ended with the boss theme.

## Gravity

Polaris' orb and the Scaldron sinkhole pull at what is near (`nGameObject.SetGravityForce`). `GravityField` has the rules, `GravityFields` applies them.

- The client works out the pull on its own hero from GravityForceUpdate, four times a second (0x9bec30), so the server's numbers have to be the same. Read in the running client, both gave the same direction and strength.
- The pull is whole where the two touch and nothing at the edge. Only the other team feels it.
- **A walker is not moved.** It walks faster with the pull, up to double, and slower against it, down to a tenth (0x9ea73d). **A shot** is moved.

## Orbs

The players' texts call them capsules: green for health, blue for power. `OrbDrops`, `OrbRules` and `DropRing`.

- **Who drops them.** Enemies, and health obelisks when used. An enemy's data can name what it drops (`dropType`, bits 2 orb, 4 catalyst, 8 loot, 16 DNA); one that names nothing may drop anything.
- **How many** (0x9ce140). The challenge value times `OrbDifficultyScale` (5 at every difficulty). Each full 100 is an orb and the rest a chance of one more: a minion worth 6 drops one 30% of the time, an obelisk worth 100 drops five.
- **Which** (0x9fb360). Health weighs `5 × the share the squad lacks + 2`, power the same, averaged over the squad.
- **How long they lie there.** 30 seconds (`lifetime` in their data); those placed on the map have none and stay.
- **Resurrect orb** (0x9faf90). Instead of a health orb, 30 s and 20 kills after a hero died, once for a death and three times in a level. A click takes it.
- **Where** (0x9cbde0). In a ring around the source, in no order, on ground one can stand on. The next ring is 2.5 further out.
- **What they give.** `HealthOrbPercentage` and `ManaOrbPercentage`, 10% each, for every living hero of the squad; `ResurrectOrbPercentage`, 50%, for one dead hero. Orb Effectiveness adds to it. One nobody needs says so and stays.

## Approximate

- That a point counts at `directorSpawnRadius`, and that "doing well" means health: from the names only.
- The order of big, half and skipped spikes, and that half is half: Darkspin's, which cites a talk by EA.
- Spike points within 20 of each other are one fight. The alternatives of one fight have from 1 to 12 points in the data, which would differ far too much otherwise.
- The kinds a level's configuration lists as `agent` (not the Mutation Agent) never come: the client only wants them with two players or more.
- An elite's affixes are drawn from those the captains have at that difficulty, without the auras. The original took a finished enemy from EA's servers, by the noun's `eliteAssetIds`; only its number of affixes is in the data.
- **How strong a wave is.** `hordeWaveChallenge` (50) alone made waves worth 31 points. Read off the experience bar in films of 1-1 to 6-3, a wave
  is worth 68 with the captain's horde (69 waves without the last) and 60 on the way (44 waves); 150 and 21 more each give 70, a plain 150 gives 64.
  In the tutorial's film 7 to 10 enemies come with each. How EA used the 50, `hordeChallengeRamp` (20), `hordeWaveTimeScale` (0.3) and
  `hordeWaveCountBase` (1.5) is not known.
- A horde's enemies go for the heroes at once.
- Touching an orb was handled on EA's servers only. That it helps the whole squad and allies nearby is in the game's own tips; how near (20) is Darkspin's. Taking them away after their `lifetime` was done there too.
- That the planet's boss comes in every fourth level is Darkspin's reading.
- `MakeElite` does nothing in the client. What it gives here is read from the scripts that call it.
