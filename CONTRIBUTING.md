# Helping with Phylum

The aim is a server that plays like the original, as close to one-to-one as the evidence allows. EA's server code is gone, so an exact copy cannot be promised, but every rule should come from the game itself wherever the game holds it. Where it does not, the rule is reconstructed and marked as approximate, so it can be replaced when better evidence turns up.

How to build it is in [BUILD.md](./BUILD.md), what is planned in [PLAN.md](./PLAN.md), and how each part works in [docs](./docs). The launcher's guide has a part for developers as well.

## Rules

- Run the game's own scripts and data. Do not rewrite game rules that the files already contain.
- `scriptapi.cpp` only translates. Real behaviour goes in C++, in small classes with one job.
- Every change passes `scripts/windows/verify.ps1`, and new logic comes with tests.
- Commits use the `feat(scope):` and `fix(scope):` style.
- Never add game files, including anything extracted from them.

## How we work

- **The game's own scripts run unchanged.** Darkspore's abilities, effects, enemy conditions and objectives are compiled Lua scripts. Phylum runs that original bytecode on Lua 5.1, instead of decompiled or rewritten copies, so the logic inside them is the original logic.
- **C++ rebuilds the engine underneath.** The scripts call engine functions, such as dealing damage, starting an effect, finding targets or moving an object. Phylum's C++ server provides those functions, built as small classes with one job each. An adapter in `scriptapi.cpp` only translates between the scripts and the server.
- **Mapping the scripts.** Every game script is disassembled into one listing, so we can read exactly what a script does. A contract check compares every engine function the scripts call against what the server provides, and a gap log records any missing function a script reaches in play.
- **Reading the client.** Where the game client holds a rule the server needs, such as a packet layout, a data table or an engine function, we read it from `Darkspore.exe` and cite the address in the code and docs.
- **The game's data files.** Numbers come straight from the game: tuning tables, level configurations, class attributes and AI definitions.
- **Marking what is approximate.** Where nothing in the game settles a rule, it is reconstructed from gameplay videos and other community work, and recorded as approximate in [docs](./docs).
- **Checking every change.** Unit tests, a self-check that runs every ability script, modifier and projectile checks, and testing in the real game.
