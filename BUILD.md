# Building Resurrection Capsule Server

* [Docker](#docker)
* [Linux](#linux)

## Docker
The process of building the ReCap server with a Docker container can be executed from any system, as long as you have Docker installed.
1. Build the Docker image:
   ```bash
   git clone https://github.com/IgnjatRadojicic/Resurrection-Capsule-Original-Lua-Cpp
   cd Resurrection-Capsule-Original-Lua-Cpp/
   docker-compose up
   ```
2. Run the Docker container (will build and run the server locally):
   ```bash
   docker run -v $(pwd)/darkspore_server:/recap -P --network=host -it recap-server
   ```

## Linux
1. Install dependencies:
   * Ubuntu: `sudo apt install g++-13 cmake libfindbin-libs-perl libstdc++-13-dev build-essential`
2. Download the Resurrection Capsule Server repository and prepare:
   ```bash
   git clone https://github.com/IgnjatRadojicic/Resurrection-Capsule-Original-Lua-Cpp
   cd Resurrection-Capsule-Original-Lua-Cpp/darkspore_server
   ```
3. Compile:
   ```bash
   ./build.sh
   ```

## Tests
For testing abilities in the real game, set `TEST_MOB_HEALTH` in the server's `config.xml` to give every mob that much health. Zero, the default, leaves them as they are.

Set `TEST_FULL_OVERDRIVE` to `1` to start with a full Overdrive bar.

Set `TEST_ENEMIES_AT_SPAWN` to a number (at most 12) to put that many of the level's special enemies in a ring 6 m around the hero's spawn point, so abilities can be tried straight away. Only specials are used: minions placed by hand have stayed invisible or crashed the client. Zero, the default, puts none. The server has no navigation mesh yet, so on a very small island one may stand past the edge.

Set `TEST_LAYOUT_SEED` to a number to get the same layout of a level every time (which obelisks, objects and spawn points it uses). Zero, the default, rolls a new one for each game.

Set `TEST_START_AT` to a position, such as `-177 -86 0`, to start the level at the ground nearest to it instead of at its start.

Set `TEST_EVERYTHING_UNLOCKED` to `true` before you register to get an account with every hero, part and upgrade. Without it a new player starts as after the tutorial: level 3, 100 DNA, Blitz, Sage and one hero to choose.

`build.ps1` builds and runs the unit tests in `darkspore_server/tests`, and stops if one fails.

To check that game scripts have not got worse, run this with the game installed:
```powershell
.\check-scripts.ps1 -GameBin "C:\Program Files (x86)\Steam\steamapps\common\Darkspore\DarksporeBin"
```

## Windows
Needs no Visual Studio install. From PowerShell, in `scripts/windows`:
1. Download the tools. This accepts the Visual Studio license, and uses about 3 GB in `.tools`, or the folder given with `-ToolsDir`:
   ```powershell
   .\setup-tools.ps1 -AcceptMsvcLicense
   ```
2. Build:
   ```powershell
   .\build.ps1
   ```
3. To also install it into the game, close the server and pass the game's `DarksporeBin` folder. The old server is kept as `recap_server.previous.exe`:
   ```powershell
   .\build.ps1 -GameBin "C:\Program Files (x86)\Steam\steamapps\common\Darkspore\DarksporeBin"
   ```
4. Once the game's server data is installed, and again whenever it is rebuilt, write the AI's gambits into it. The installer's export leaves them out, and without them pets, turrets and sprites do nothing. It also garbles who fights at all, which the second script repairs. The third takes out the levels' walking maps, without which nothing knows where the ground is. The last mends 35 enemies the export cuts off, which stand still otherwise:
   ```powershell
   python ..\phase_gambits.py --game "C:\Program Files (x86)\Steam\steamapps\common\Darkspore"
   python ..\aggro_types.py --game "C:\Program Files (x86)\Steam\steamapps\common\Darkspore"
   python ..\nav_maps.py --game "C:\Program Files (x86)\Steam\steamapps\common\Darkspore"
   python ..\challenge_values.py --game "C:\Program Files (x86)\Steam\steamapps\common\Darkspore"
   python ..\elite_nouns.py --game "C:\Program Files (x86)\Steam\steamapps\common\Darkspore"
   ```
