# Building Phylum

* [Docker](#docker)
* [Linux](#linux)
* [Windows](#windows)
* [Tests](#tests)
* [Launcher](#launcher)

## Docker
The process of building the server with a Docker container can be executed from any system, as long as you have Docker installed.
1. Build the Docker image:
   ```bash
   git clone https://github.com/IgnjatRadojicic/Phylum
   cd Phylum/
   docker-compose up
   ```
2. Run the Docker container (will build and run the server locally):
   ```bash
   docker run -v $(pwd)/darkspore_server:/recap -P --network=host -it recap-server
   ```

## Linux
1. Install dependencies:
   * Ubuntu: `sudo apt install g++-13 cmake libfindbin-libs-perl libstdc++-13-dev build-essential`
2. Download this repository:
   ```bash
   git clone https://github.com/IgnjatRadojicic/Phylum
   cd Phylum/darkspore_server
   ```
3. Compile:
   ```bash
   ./build.sh
   ```

## Tests
For testing abilities in the real game, set `TEST_MOB_HEALTH` in the server's `config.xml` to give every mob that much health. Zero, the default, leaves them as they are.

Set `TEST_FULL_OVERDRIVE` to `1` to start with a full Overdrive bar.

Set `TEST_ENEMIES_AT_SPAWN` to a number (at most 12) to put that many of the level's special enemies in a ring 6 m around the hero's spawn point, so abilities can be tried straight away. Only specials are used: minions placed by hand have stayed invisible or crashed the client. Zero, the default, puts none.

Set `TEST_LAYOUT_SEED` to a number to get the same layout of a level every time (which obelisks, objects and spawn points it uses). Zero, the default, rolls a new one for each game.

Set `TEST_START_AT` to a position, such as `-177 -86 0`, to start the level at the ground nearest to it instead of at its start.

Set `TEST_PARTY_SIZE` to a number from 2 to 4 to play together without a party: a mission waits for that many players, and whoever starts one while another waits joins it.

Set `TEST_EVERYTHING_UNLOCKED` to `true` before you register to get an account with every hero, part and upgrade. Without it a new player starts with the tutorial, and after it has level 3, 100 DNA, Blitz, Sage and one more hero to choose.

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
4. Once the first launch has extracted the game's server data, and again whenever it is rebuilt, mend that data. The extraction leaves out what creatures do in a fight, the levels' walking maps, their walls, the heroes' pictures and more. Do it after an update too. This needs Python 3:
   ```powershell
   python ..\game_data.py --game "C:\Program Files (x86)\Steam\steamapps\common\Darkspore"
   ```
   It runs the scripts beside it one after the other. Each says at its top what it mends.

## Launcher
Needs the [.NET 10 SDK](https://dotnet.microsoft.com/download). In `launcher`:

* `dotnet build Phylum.Launcher.slnx` builds it, `dotnet test` in each folder of `tests` runs its tests. Set `PHYLUM_TEST_GAME` to the game's folder to also run those that read the real game.
* `bash try.sh PATH_OF_RECAP_SERVER` opens it on Linux with everything beside it, with its own data. Needs MinGW (Debian and Ubuntu: `g++-mingw-w64-i686-win32`).
* `bash pack.sh` makes an installer for Windows or an AppImage for Linux. The AppImage needs `squashfs-tools`.

To make a release, run "Release Phylum" under Actions on GitHub. It makes a draft. Once you publish the draft, installed launchers update to it.

To try an update before that, start an installed launcher with `PHYLUM_UPDATES` set to the output folder of `pack.sh`.
