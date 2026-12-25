Phylum lets you play Darkspore alone, on your own computer, without EA's servers. It starts the server, signs you in and keeps your progress. You do not need an account.

This is an early version. If something goes wrong, please open an issue and add the file from **Settings > Save logs**. Your user name, computer name and passwords are taken out of it.

## What you need

- 64-bit Windows 10 or 11, or Linux with Steam and Proton Experimental
- Darkspore from Steam. The free demo is enough, because it holds the whole game (6 GB). Phylum helps you to get it
- About 1 GB of free space beside the game

## Windows

1. Download `PhylumLauncher-win-Setup.exe` below and open it.
2. Windows says that it does not know the publisher, because this version is not signed yet. Click **More info**, then **Run anyway**. You can check the file first, see below.
3. If Microsoft's C++ runtime is missing, the setup asks whether it may install it. Click **Install**.
4. Phylum opens by itself. On the first start it unpacks what it needs from the game. When that is done, press **Play**.

If you do not want to install anything, take `PhylumLauncher-win-Portable.zip` and start `Phylum.exe` in it.

## Linux

1. Install **Proton Experimental** in Steam, under Tools.
2. Download `PhylumLauncher.AppImage` below.
3. Allow it to run: in its properties, or with `chmod +x PhylumLauncher.AppImage`.
4. Open it and press **Play** when it is ready.

## Good to know

- **Skipping the films:** press Escape while they play.
- **Signing in:** the game does it by itself. If you see a login form, wait a moment and do not register.
- **Updates** come by themselves. They install when you restart Phylum, never during a game.
- **Uninstalling** keeps your progress. It is in `%LocalAppData%\Phylum` on Windows and in `~/.local/share/Phylum` on Linux. Delete that folder too if you want everything gone.
- **Playing with friends** is not in this version.

## Is the file the real one?

GitHub built these files from the code in this repository, and keeps a proof of it. With [GitHub's command line](https://cli.github.com) anybody can check it:

```
gh attestation verify PhylumLauncher-win-Setup.exe --repo IgnjatRadojicic/Phylum
```

`checksums.txt` has the SHA-256 of each download. The other files here are for the updates, you do not need them.

Phylum is not affiliated with EA or Maxis. You need your own copy of the game.
