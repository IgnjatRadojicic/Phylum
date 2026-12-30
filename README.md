# Phylum
<p align="center"><img src="docs/images/phylum-logo.png" width="280" alt="Phylum logo"></p>

Phylum lets you play Darkspore again, alone or with friends. EA closed the servers in 2016, and because the game needs them even for a single player, it stopped working for everyone. Phylum brings its own server, so the game runs on your own computer, and it stays as close to the original as we can get it.

It is still in testing. The campaign can be played and so can co-op and PvP, but expect bugs.

## What you need

- 64-bit Windows 10 or 11, or Linux with Steam and Proton Experimental
- Darkspore from Steam. The free demo is enough, because it holds the whole game
- About 7 GB of free space, most of it for the game

## Play

1. Download the newest version from [Releases](https://github.com/IgnjatRadojicic/Phylum/releases).
2. **Windows:** open `PhylumLauncher-win-Setup.exe`. Windows does not know us yet, so click **More info** and then **Run anyway**.
   **Linux:** make `PhylumLauncher.AppImage` executable and open it.
3. Phylum finds your game or helps you get it. The first start takes a minute, because it reads what it needs from the game.
4. Press **Play**.

To play with a friend, click **Open to friends** and send them the code. You both need the same version of Phylum.

## If something breaks

Open an [issue](https://github.com/IgnjatRadojicic/Phylum/issues) and add the file from **Settings > Save logs**. Your user name, computer name and passwords are taken out of it. For a quick question, ask on our [Discord](https://discord.gg/q3xqKURcsz).

## More

- **The guide** in the launcher explains the heroes, the maps, playing with friends and common problems.
- **Run a server that is always on:** [docs/hosting.md](./docs/hosting.md)
- **Build it yourself or help:** [BUILD.md](./BUILD.md) and [CONTRIBUTING.md](./CONTRIBUTING.md)

## Credits

Phylum grew out of ReCap, the [Resurrection Capsule](https://github.com/Resurrection-Capsule/Resurrection-Capsule) project, whose people kept Darkspore alive for years. Phylum would not exist without them. The full history of their [server](https://github.com/Resurrection-Capsule/recap_server_cpp) is kept in this repository.

* dalkon, for migrating the project from Python to C++, and developing the majority of the ReCap server code from 2019 to 2022
 * Splitwirez, for being our main consultant regarding the way Darkspore used to work, our designer, and the developer of the Resurrection Capsule Hub
 * r0ptr, for fixing the CMake build process, allowing us to continue the project after a huge hiatus, and for helping with coding in general
 * VitorMM (vitor251093), JeanxPereira and benjaminhottell, for their work on the upstream server
 * mysteryretsym, for moderating the ReCap Discord server for many years
 * All the members from our Discord server that helped testing and developing the server!

### Special thanks

* Emd (Discord)
* haradons (Discord)
* nonchip (Github)
* Otomachi Una (Discord)
* Snek (Discord)

## License

GNU GPL, version 3 or later: [LICENSE](./LICENSE). Licenses of the libraries: [LICENSES.md](./LICENSES.md).

Phylum is an unofficial fan project and not affiliated with EA or Maxis. You need your own copy of Darkspore.
