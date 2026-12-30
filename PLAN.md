# Solo campaign plan

Goal: play the Darkspore campaign alone from start to finish, with working combat, enemies, bosses, loot and progression.

The result should play recognisably like the original. It cannot be exact, because EA's server code is gone. Where the game's files hold a rule, we use it. Where they do not, we reconstruct it from the client and from videos, and mark it as approximate.

The campaign alone comes first (stages 1 to 6). After it come a launcher, playing with friends, and community servers (stages 7 to 12).

## How we work

- Copy the original one to one, its odd sides included. Something that looks wrong but is what EA's files or client do stays as it is.
- Run the game's own scripts and data. Do not rewrite game rules that the files already contain.
- `scriptapi.cpp` only translates. Real behaviour goes in C++, in small classes with one job.
- Every change passes `verify.ps1`, which runs the build, unit tests, script check, flight tests and script contract check.
- Add tests with new logic. The game is for judging look and feel, not routine checks.
- Name server crashes from dumps and the linker map. Do not guess.
- Never add game files to the repository.
- Commit small steps as `feat(scope):` or `fix(scope):`.

## Where we are

| Area | State |
| --- | --- |
| Original script bytecode on Lua 5.1 | Done |
| Script adapter | Working, some placeholders remain |
| Ability scripts registered | 478 |
| Modifier scripts started by the check | 766 started, 214 fail on engine functions the server lacks (mostly level and objective ones) |
| Abilities passing the self-check | 365 of 475 (most of the rest are enemy and campaign abilities); hero sweep clean for all 25 heroes (2026-12-23) |
| Basic attacks in play | Working |
| Client crash while loading a level | Believed fixed (hero matrix), being tested by hand |
| Client crash on the vote screen | Believed fixed (hero matrix), being tested by hand |

## Stage 1: Combat foundation

Make every hero's abilities work.

- [x] Log calls to functions the adapter does not have
- [ ] Find the cause of the load crash, starting with the data sent at login
- [x] Build `ModifierManager`, proven first on one simple effect such as a slow
- [x] Work out the `ModifierCreated`, `ModifierUpdated` and `ModifierDeleted` packets
- [x] Implement `AddAttributeModifier` and the `nModifier` functions (see `docs/modifiers.md` for what is still approximate)
- [x] Send modifiers the ability events beyond stacking, such as `TookDamage` and `DealtDamage`
- [x] Start hero and mob passive modifiers
- [x] Stop a modifier's child threads when it ends, which `modifier_cryosboss_passive` needs
- [x] Check whether stat changes made by abilities stick after an interrupted cast (they end with the cast, even if Deactivate fails)
- [x] Clear a pooled Lua thread's old cast context, so a reused thread cannot read it
- [x] Reconstruct how attribute changes combine (the order is approximate, see `docs/modifiers.md`)
- [x] Fix projectile abilities (see `docs/projectiles.md` for what is still approximate)
- [x] Implement `CreateThreadForObject` and the remaining `nAbility` functions (only `GetWarmupAnimation` is left, used once)
- [x] Work out `TransformVector`, and replace adapter placeholders such as `IsPet` (the client has no `IsPet`: a creature owned by a creature)
- [x] Apply cooldowns and mana from scripts, instead of the fixed reply cooldown
- [x] Apply armour, resistances and damage types in `TakeDamage` (see `docs/damage.md` for what is still approximate)
- [x] Build hero stats as the client does: class base and primary stat shares, and the weapon's damage range (part stats and stat caps wait for equipping, see `docs/damage.md`)
- [x] Raise the remaining ability events, such as `Dodged`, `NearbyDeath` and `UsedAbility` (still unsent: `ModifierInstanceAdded`/`Removed`, `BreakRoot`, `StartedNewAction`, `InterruptModifier`, `PlayerSwap`, `NearbyDamage`, `LostModifierOfType`, `Incorporeal`; `CrystalBonus` in stage 5)

Done when: every hero's abilities run in play, effects apply and expire, and loading is reliable.

## Stage 2: A level that fights back

Make one level, 1-1, play properly.

- [x] Choose the level's layout from a seed, as the client does
- [x] Let enemies idle or wander until they notice someone, then open the fight (only with `AI_MOBS` on)
- [x] Threat: enemies go for whoever hurt them most and alert their friends (in the data only 12 of 586 ever give up)
- [x] Find out whether the game's files hold a walking map (they do, for every level, and the server uses them: `docs/navigation.md`).
- [x] Spawn the level's enemies from its marker sets, removing the temporary one per group limit (`docs/director.md`; hordes come with the triggers)
- [x] Build level triggers (spawn, teleporter; the game has no checkpoints) on `TriggerArea` and `TriggerOccupancy`, with the hero-only modes, once-only and dwell time the client keeps (see `docs/abilities.md`), then remove the old `TriggerVolume` object class
- [x] Read how `aidefinition` and `phase` data drive enemies
- [x] Turn the enemy AI on by default once threat works and the ground is settled
- [x] Use `directortuning` and `difficultytuning` for pacing and scaling
- [x] Hero death, squad swapping and level failure
- [x] Health obelisks and orb drops (`docs/director.md`)
- [x] Replace placeholder enemy hit reactions (`docs/damage.md`)

Done when: 1-1 has its full enemy population, enemies fight back, and you can win or lose.

## Stage 3: Bosses and finishing a level

- [x] Run the `lua/objective_*` scripts, replacing placeholder objectives
- [x] Remove the objective update sent on every tick
- [x] Boss spawning, phases and boss obelisks
- [x] Real level completion, ending the level from the game's rules
- [x] Fix `template_ability_cone` dependents and the 23 failing scripts, or confirm the demo lacks their files

Done when: a level can be completed through its boss, with objectives and medals tracked.

## Stage 4: Campaign flow

- [x] Fix the vote-screen crash
- [x] Chain voting between levels, and moving to the next level
- [x] Support all campaign levels in the level table
- [x] Fix new accounts starting at 7-1
- [x] Start new accounts properly, including the tutorial if the demo allows
- [x] Handle levels beyond world 6, or remove them from the choice
- [x] Test every level in worlds 1 to 6

Done when: a full run through all six worlds is possible in one session.

## Stage 5: Rewards and progression

- [ ] Read `lua/LootRules.lua` and work out the `lootpreferences` tables
- [ ] Generate items from `lootprefix`, `lootsuffix` and `lootrigblock`
- [ ] Item drops and pickup
- [ ] Real cash-out, replacing the fixed 50 DNA and medals
- [ ] Crystals from `crystaltuning`
- [ ] XP, levels and `unlockstuning`
- [ ] Save rewards to the account
- [ ] Finish hero editing and equipment

Done when: playing earns gear and progress that persist between sessions.

## Stage 6: Polish

Every detail that is left in the single player game, not only the balance.

**Rules**
- [ ] The daily bonus on the first reward of a day
- [ ] Script events that are still missing (hits nearby, new modifiers)
- [ ] The shop: decide about changing offers (none, since the game cannot show any)
- [ ] Balance against gameplay videos and player memory: enemy health and damage, DNA, experience, drops
- [ ] Shots and walls: the server lets shots through walls
- [ ] Hero pictures by account, not only by hero

**Looked at in the game**
- [ ] Each hero through the campaign
- [ ] Weaknesses, life steal, damage from behind, refused modifiers
- [ ] Items with special powers
- [ ] Selling, buying back, the full bag, crystals, the resurrection capsule
- [ ] The first launch and tutorial from nothing

**Around the game**
- [ ] "Network connection was lost" in the chat after login
- [ ] Decide whether the full 5.3.0.127 game is needed
- [x] Remove the hero pictures and the two large game lists from this repository
- [x] Remove the game data that was still in `res/data` (the list of heroes, the old launcher's pages, pictures and a font)
- [ ] Update the setup guide for a first-time player

Done when: someone else can follow the README and finish the campaign.

## Stage 7: Launcher

An Avalonia app (.NET) for Windows and Linux. Its structure, main libraries and login design are agreed on before the code, and it is reviewed in small pieces.

- [ ] Find the game, or show how to get it. Never host it or link to copies
- [ ] Finish the setup by itself: extract the game's data and run what `game_data.py` does
- [ ] Main screen with Play, Friends and Servers, in a plain layout first
- [ ] Profiles with a name, a hidden id and a secret key, to export and import. Existing saves carry over
- [ ] Single player without the login screen: the launcher signs the game in, and the server listens on this computer only
- [ ] Linux: find an installed Wine or Proton
- [ ] No EA art, logos or fonts, and a "not affiliated with EA or Maxis" note

Done when: a new player installs it, picks a name and plays, without a command line.

## Stage 8: Two players

The test that decides whether the stages after it are worth building.

- [ ] Two players finish 1-1 together

## Stage 9: Open to friends

- [ ] An invite code with the host's address, at home first, then over the internet
- [ ] The host accepts, declines and removes people
- [ ] Friends bring their own heroes and keep what they earn

## Stage 10: Community servers

- [ ] Each server has its own accounts and progress
- [ ] Sign-in with OAuth 2.1 through an existing library, and a one-time ticket for the game, which cannot carry a token
- [ ] Hash passwords, which are plain text today
- [ ] Setup in one go: game folder, server name, admin, who may join
- [ ] Fewer open ports, with a test from outside

## Stage 11: Public server list

- [ ] A small central service: opt-in list, free addresses, connection test, admin page for reports
- [ ] It never handles game traffic, accounts or progress, and everything else works without it
- [ ] Privacy: collect little, delete on a schedule, let players download and delete their data

## Stage 12: Later

- [ ] Bots as teammates (any time after stage 8)
- [ ] Plugins: settings first, then script add-ons with strict limits
- [ ] PvP

## Risks

- **Enemy AI:** the largest unknown. It may need much of what EA's server did.
- **Packet formats:** a wrong field can crash the client, as the ability reply did.
- **Lost formulas:** drop rates look recoverable, but cash-out and stat maths may be approximate.
- **The demo:** it may lack some content, which would mean moving to the full game.
- **Unverified data:** several files here have only been identified by name so far.

## Open decisions

- Whether the fork should enable GitHub issues.
- Whether to send fixes to the ReCap project.
- When to move from the demo to the full game, if a legitimate copy can be found.
