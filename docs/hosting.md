# Hosting a server that is always on

`phylum-server` is the launcher's **Open server** without a window, for a Linux computer that is always on, such as a rented one. Players
join it with a code, exactly as they join a friend.

**Not for strangers yet.** Everybody with a code can play, and nobody can be banned so far. Give codes only to people you trust.

## What it needs

- 64-bit Linux with systemd, OpenSSL 3 and libnuma (`sudo apt install libssl3 libnuma1` on Debian and Ubuntu)
- One open UDP port, 42200. No other port is for the outside
- About 1 GB of disk. Measured: two levels at once took 3 to 8 % of one core and 50 MB, 200 players in the connection alone 160 MB

## Setting it up

The order matters: the data folder has to be there before `setup`, or the data lands in your home folder. `setup` says where it writes.

1. Build the game server, then the pack, on your own computer:

   ```
   launcher/pack-server.sh darkspore_server/build/recap_server .
   ```

2. Read what the server needs out of the game, also on your own computer, because Darkspore itself is not needed on the server:

   ```
   tar -xzf phylum-server.tar.gz
   PHYLUM_DATA="$PWD/server-data" phylum/phylum-server setup "$HOME/.steam/steam/steamapps/common/Darkspore"
   tar -C server-data -czf game-data.tar.gz server/data
   ```

   Do not give `game-data.tar.gz` to others. It comes from the game.

3. Copy both files to the server and unpack them there:

   ```
   sudo useradd --system --home-dir /var/lib/phylum --shell /usr/sbin/nologin phylum
   sudo install -d -o phylum -g phylum -m 700 /var/lib/phylum
   sudo tar -C /opt -xzf phylum-server.tar.gz
   sudo -u phylum tar -C /var/lib/phylum -xzf - < game-data.tar.gz
   ```

4. Write the settings, if the usual ones do not fit:

   ```
   sudo -u phylum tee /var/lib/phylum/appsettings.json <<< '{ "Name": "My Server", "Guests": 16, "Address": "play.example.com" }'
   ```

   | Setting | Means | Usually |
   |---|---|---|
   | `Name` | What players see | `Phylum Server` |
   | `Guests` | So many at once, 200 at most | 16 |
   | `Port` | The UDP port | 42200 |
   | `Address` | The server's address or domain, for the codes | asked of a public server at each start |
   | `BackupEvery` | How often everything is packed into `backups` | `1.00:00:00`, a day |
   | `BackupsKept` | So many of them stay | 14 |

   Only this file counts, never an environment variable.

5. Open the port and start:

   ```
   sudo ufw allow 42200/udp
   sudo cp /opt/phylum/phylum-server.service /etc/systemd/system/
   sudo systemctl daemon-reload
   sudo systemctl enable --now phylum-server
   journalctl -u phylum-server -n 20
   ```

## Every day

```
sudo -u phylum /opt/phylum/phylum-server invite        a code for one player, good for 24 hours
sudo -u phylum /opt/phylum/phylum-server who           who is here
sudo -u phylum /opt/phylum/phylum-server remove NAME   sends somebody away. They come back only with a new code
```

- **It crashes or hangs:** it starts again by itself within two minutes, and players come back with the code they had. What was won since
  the last save is lost. The end of the log stays as `logs/crash-….log` in the data folder.
- **Backups** hold all progress and the server's key, so keep them private. They are on the same disk: copy them elsewhere now and then.
- **A new version:** stop the service, unpack the new pack over `/opt/phylum`, start it. Players need the same version of Phylum.
- **Another computer:** take the newest backup along. With the server's key in it, players' launchers know the server again.
