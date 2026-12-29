# Phylum
<p align="center"><img src="docs/images/phylum-logo.png" width="280" alt="Phylum logo"></p>

Phylum is a local server for Darkspore. Its goal is to bring back the closest one-to-one copy of the original game that can be made: the same combat, enemies, bosses, loot and progression, behaving the way they did when EA's servers were still running.

Phylum comes from ReCap, the [Resurrection Capsule](https://github.com/Resurrection-Capsule/Resurrection-Capsule) project. It started as a fork of [recap_server_cpp](https://github.com/Resurrection-Capsule/recap_server_cpp), and that repository's full commit history is kept here. Tested on the Steam Demo (5.3.0.103).

This is an unofficial community project, not affiliated with EA or Maxis. You need your own copy of Darkspore. Game scripts are extracted from your own install. Some data and images inherited from ReCap are still in this repository, and the aim is to remove them too.

## Where we come from

We fully respect all the work that has been done before us. ReCap's developers and community spent years keeping Darkspore alive: they rebuilt the login and network protocols, moved the server from Python to C++, mapped how the game used to work, and kept a community together after the official servers closed. Phylum would not exist without them. Their names stay in the credits below, and their history stays in this repository.

## Goal

The aim is a server that plays like the original, as close to one-to-one as the evidence allows. EA's server code is gone, so an exact copy cannot be promised, but every rule should come from the game itself wherever the game holds it. Where it does not, the rule is reconstructed and marked as approximate, so it can be replaced when better evidence turns up.

The first milestone is the campaign played alone from start to finish. Multiplayer comes after that.

## How we do it

- **The game's own scripts run unchanged.** Darkspore's abilities, effects, enemy conditions and objectives are compiled Lua scripts. Phylum runs that original bytecode on Lua 5.1, instead of decompiled or rewritten copies, so the logic inside them is the original logic.
- **C++ rebuilds the engine underneath.** The scripts call engine functions, such as dealing damage, starting an effect, finding targets or moving an object. Phylum's C++ server provides those functions, built as small classes with one job each. An adapter in `scriptapi.cpp` only translates between the scripts and the server.
- **Mapping the scripts.** Every game script is disassembled into one listing, so we can read exactly what a script does. A contract check compares every engine function the scripts call against what the server provides, and a gap log records any missing function a script reaches in play.
- **Reading the client.** Where the game client holds a rule the server needs, such as a packet layout, a data table or an engine function, we read it from `Darkspore.exe` and cite the address in the code and docs.
- **The game's data files.** Numbers come straight from the game: tuning tables, level configurations, class attributes and AI definitions.
- **Marking what is approximate.** Where nothing in the game settles a rule, it is reconstructed from gameplay videos and other community work, and recorded as approximate in [docs](./docs).
- **Checking every change.** Unit tests, a self-check that runs every ability script, modifier and projectile checks, and testing in the real game.

## Status

| Area | State |
| --- | --- |
| A new player | Registration, the film on the ship, the tutorial, and the first levels opening abilities one by one |
| Levels | The 24 planets of the first round (1-1 to 6-4) were each entered and finished in tests, most with development commands. Of the later rounds, two levels were tested |
| Enemies | Full population, elites, hordes and captains, with the game's own AI definitions |
| Bosses and results | Objectives, medals, rewards, and going on to the next planet for a better one |
| Heroes | All 100 run their abilities without a script error in the check |
| Damage, effects | The game's own scripts and formulas. What is approximate is marked in [docs](./docs) |
| Items and the ship | Loot, crystals, wearing items, the shop, upgrades, buying back |
| Not there | Planet effects are off. No multiplayer |

## What this project changes

- **Hero abilities:** read from the game's player classes, because `creature_templates.json` has them all set to 0.
- **Attack crash:** the game crashes on an unknown ability ID in an ability reply, so replies now carry valid IDs.
- **Stuck actions:** ability replies now echo the sequence number of the client's command, and send a real cast start time.
- **False level end:** squad abilities no longer tell the game the boss is dead.
- **Ability scripts:** the server runs the game's original compiled scripts on Lua 5.1, instead of decompiled copies on LuaJIT. An adapter in `scriptapi.cpp` connects them to server functions.
- **Effects:** a modifier system applies buffs, debuffs and passives, and sends them to the client. See [docs/modifiers.md](./docs/modifiers.md).
- **Script check:** `recap_server --check-scripts` loads every script and tests each ability against fake objects, with no game needed.
- **Build:** repaired the dead RakNet and LuaJIT sources, and added Windows scripts that need no Visual Studio install.

## Getting started on Windows

1. Install Darkspore. The Steam Demo works.
2. Download the [latest ReCap release](https://github.com/Resurrection-Capsule/Resurrection-Capsule/releases/latest) and extract it into the game's `DarksporeBin` folder.
3. Build this server and install it into the game:
   ```powershell
   cd scripts\windows
   .\setup-tools.ps1 -AcceptMsvcLicense
   .\build.ps1 -GameBin "C:\Program Files (x86)\Steam\steamapps\common\Darkspore\DarksporeBin"
   ```
   The first command accepts the Visual Studio license and downloads about 3 GB of tools into `.tools`. Use `-ToolsDir` to put them somewhere else, and pass the same folder to `build.ps1`. See [BUILD.md](./BUILD.md) for more.
4. Start `RecapLauncher.exe` from inside `DarksporeBin`. Starting it from anywhere else fails with error 267, so use a shortcut with "Start in" set to that folder. Keep the server and game open while playing.
5. Wait for **Singleplayer** to enable. The first launch extracts files from your game, which takes a few minutes.
6. Close the launcher and mend the extracted data, once. It needs [Python 3](https://www.python.org/downloads/) and takes a few seconds:
   ```powershell
   python ..\game_data.py --game "C:\Program Files (x86)\Steam\steamapps\common\Darkspore"
   ```
   The extraction loses part of the game's data. Without this step a new player's game never gets past the login, pets and turrets do nothing, some enemies stand still, and shots fly through walls and the ground.
7. Start the launcher again and register a local account. Use a throwaway name, email and password, because the game's protocols are not secure.

### Two things to set up

- **Web port:** `SERVER_HTTP_PORT` in `Server\config.xml` must match `port` in `RecapHooks.toml`. This server defaults to 8081, and the ReCap release expects 80. Change either one so that they match.
- **A new account** begins with the film on the ship, the tutorial and the ship's own lessons, as in the original. Your first levels then open your other abilities one by one. To have every hero, item slot and level open at once instead, set `TEST_EVERYTHING_UNLOCKED` to `true` in `Server\config.xml` before you register.

### Updating

1. Close the game, the launcher and the server.
2. Get the new version (`git pull`) and run the `build.ps1` line from step 3 again. It keeps the old server as `recap_server.previous.exe`.
3. Run the `game_data.py` line from step 6 again. New versions often take more out of the game's files, and running it twice does no harm.

Your accounts are in `Server\storage` and stay as they are.

### If something is wrong

| What you see | What to do |
| --- | --- |
| The launcher fails with error 267 | Start it from inside `DarksporeBin` (step 4) |
| **Singleplayer** stays grey, or the game finds no server | Wait for the first extraction to end, then compare the two ports above |
| Enemies or pets stand still, or shots go through walls | Run `game_data.py` (step 6). The server's window names the missing file, such as "no walls for" |
| A new player's game never gets past the login, and the server's window says "no hero picture" | Run `game_data.py` (step 6), then start the game again |
| A new hero has only one or two abilities | That is the original's start. They open during 1-1 to 2-1 |
| A hero is white for a moment | The game paints it again after an edit. In the editor's building view heroes are always unpainted |

## Known issues

- The game needs a login, even alone.
- Some numbers existed only on EA's servers and are estimates, such as experience for each enemy.

## Roadmap

The game's scripts hold the real combat logic, so the work is mostly finishing the API they call and then building the systems around them. The full checklist, risks and open decisions are in [PLAN.md](./PLAN.md).

| Stage | Done when | Progress |
| --- | --- | --- |
| 1. Combat foundation | Every hero's abilities run in play, effects apply and expire, and loading is reliable | Done |
| 2. A level that fights back | 1-1 has its full enemy population, enemies fight back, and you can win or lose | Done |
| 3. Bosses and finishing a level | A level can be completed through its boss, with objectives and medals tracked | Built |
| 4. Campaign flow | A full run through all six worlds is possible in one session | Built |
| 5. Rewards and progression | Playing earns gear and progress that persist between sessions | Built |
| 6. Polish | Someone else can follow this README and finish the campaign | In progress |

## Contributing

- Run the game's own scripts and data. Do not rewrite game rules that the files already contain.
- `scriptapi.cpp` only translates. Real behaviour goes in C++, in small classes with one job.
- Every change passes `scripts/windows/verify.ps1`, and new logic comes with tests.
- Commits use the `feat(scope):` and `fix(scope):` style.
- Never add game files, including anything extracted from them.

For the project Phylum comes from, see the [ReCap repository](https://github.com/Resurrection-Capsule/Resurrection-Capsule) and its [Discord](https://discord.gg/btfTw62).

## Credits
 * dalkon, for migrating the project from Python to C++, and developing the majority of the ReCap server code from 2019 to 2022
 * Splitwirez, for being our main consultant regarding the way Darkspore used to work, our designer, and the developer of the Resurrection Capsule Hub
 * r0ptr, for fixing the CMake build process, allowing us to continue the project after a huge hiatus, and for helping with coding in general
 * VitorMM (vitor251093), JeanxPereira and benjaminhottell, for their work on the upstream server
 * mysteryretsym, for moderating the ReCap Discord server for many years
 * All the members from our Discord server that helped testing and developing the server!

## Special Thanks

* Emd (Discord)
* haradons (Discord)
* nonchip (Github)
* Otomachi Una (Discord)
* Snek (Discord)

## Licenses

[![GNU GPLv3 Image](https://www.gnu.org/graphics/gplv3-127x51.png)](http://www.gnu.org/licenses/gpl-3.0.en.html)

Phylum, like the Resurrection Capsule server it comes from, is free software: you can
redistribute it and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation, either version 3 of the License, or (at your
option) any later version.

The full text is in [LICENSE](./LICENSE). Third-party library licenses are in [LICENSES.md](./LICENSES.md).
