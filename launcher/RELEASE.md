Phylum lets you play Darkspore on your own computer, alone or with friends, without EA's servers. It starts the server, signs you in and keeps your progress. You do not need an account.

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

If you do not want to install anything, take `PhylumLauncher-win-Portable.zip` and start `Phylum.exe` in it. This one does not bring Microsoft's C++ runtime: if the game server does not start, install [the x64 version from Microsoft](https://aka.ms/vs/17/release/vc_redist.x64.exe).

## Linux

1. Install **Proton Experimental** in Steam, under Tools.
2. Download `PhylumLauncher.AppImage` below.
3. Allow it to run: in its properties, or with `chmod +x PhylumLauncher.AppImage`.
4. Open it and press **Play** when it is ready.

If the game closes right after the start, 32-bit libraries are probably missing, because Darkspore is a 32-bit game:

- **Arch:** `sudo pacman -S --needed lib32-libxrandr lib32-libxinerama lib32-libxcursor lib32-libxi lib32-libxcomposite lib32-libxfixes lib32-freetype2 lib32-fontconfig lib32-gnutls lib32-libpulse lib32-vulkan-icd-loader`
- **Debian and Ubuntu:** `sudo apt install libxrandr2:i386`
- **Fedora:** `sudo dnf install libXrandr.i686`

With several monitors, start the game on the main one: on another, it may not take your clicks.

For playing with friends, Phylum needs OpenSSL 3 and `libnuma`. If **Open server** or **Join** says that encrypted connections do not work, install them: `sudo pacman -S --needed numactl openssl` on Arch, `sudo apt install libnuma1 libssl3` on Debian and Ubuntu. If you have set up a firewall, allow UDP port 42200.

If it does not open because of FUSE, start it with `./PhylumLauncher.AppImage --appimage-extract-and-run`.

## Good to know

- **The guide** in Phylum explains the heroes, enemies and maps, how playing with friends works, and what to do when something does not work. It takes the pictures and texts of the game from your own Darkspore.
- **Skipping the films:** press Escape while they play.
- **Signing in:** the game does it by itself. If you see a login form, wait a moment and do not register.
- **Updates** come by themselves. They install when you restart Phylum, never during a game. After some of them, Phylum unpacks the game's data once more.
- **Going back to an older version** does not work: once you have played with a new version, the game can crash with an older one. The same goes for a profile that you export and open on a computer with an older Phylum.
- **Shutting the computer down** during a game is all right: Phylum saves first. Give it a moment.
- **Uninstalling** keeps your progress. It is in `%LocalAppData%\Phylum` on Windows and in `~/.local/share/Phylum` on Linux. Delete that folder too if you want everything gone.

## Playing with friends

This part is new and has been tried on few computers yet. You all need the same version of Phylum, and 0.1.12 cannot connect to an older one.

- **You open your server:** click **Open to friends**, then **Open server**, and send the code to your friends. One code works for all of them until you close the server. Phylum asks you before anybody comes in. If Windows asks whether Phylum may use the network, allow it.
- **You join a friend:** open **Friends**, click **Add friend**, paste the code and click **Join**. If your friend adds you too, you need no code the next time. Your heroes come along, and your progress comes back with you.
- Send the code only to friends, in a private message: it shows your internet address. Join only people you trust, because their server decides what happens to your heroes meanwhile.
- If you come back with less than you had, Phylum tells you and can bring the old progress back. You find it later under **Profiles**, **Restore**.
- If your router does not open the way by itself, Phylum says which port to open there.
- If both of you cannot be reached from outside, use a private network such as Tailscale. Start it before you open the server. The page of your server says whether it is in the code.
- **In the game:** on the ship, open the Social window. Its **Lobby** tab shows everybody on the server. Click **Invite** beside your friend's name, and you see each other once you are in one party. Then go to Navigation and start a level together. What you type in the chat goes to all of them.

## Is the file the real one?

GitHub built these files from the code in this repository, and keeps a proof of it. With [GitHub's command line](https://cli.github.com) anybody can check it:

```
gh attestation verify PhylumLauncher-win-Setup.exe --repo IgnjatRadojicic/Phylum
```

`checksums.txt` has the SHA-256 of each download. The other files here are for the updates, you do not need them.

Phylum is not affiliated with EA or Maxis. You need your own copy of the game.
