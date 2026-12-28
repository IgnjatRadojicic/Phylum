# Hosting a server that is always on

`phylum-server` is the launcher's **Open server** without a window, for a Linux computer that is always on, such as a rented one. Players
join it by its name, such as `play.example.com`. Each gets an account at the first visit, and what they win stays on that server.

**Not for strangers yet.** The server still believes too much of what a changed game tells it. Until that is mended, a whitelist is the usual setting: keep it.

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
   | `Entry` | `Whitelist`: only players you allow, or who bring a code. `Public`: everybody with the address | `Whitelist` |
   | `Guests` | So many at once, 200 at most | 16 |
   | `Port` | The UDP port | 42200 |
   | `Address` | The server's address or domain, for the codes | asked of a public server at each start |
   | `Database` | `Sqlite`: one file, nothing to set up. Or `PostgreSql` | `Sqlite` |
   | `Connection` | Only for PostgreSQL: `Host=localhost;Database=phylum;Username=phylum;Password=…` | |
   | `HeroEditsPerHour` | How often a player may edit heroes. Each time stores two pictures. 0 is no limit | 30 |
   | `PicturesMegabytes` | Room for the pictures of all heroes that players have changed. When it is used up, newly changed heroes get their original look | 5000 |
   | `LiveLog` | `true` writes down everything that happens in a level, for looking into a fault. Several megabytes an hour for each level | `false` |
   | `Chat` | The chat's limits, see below | |
   | `BackupEvery` | How often everything is packed into `backups` | `1.00:00:00`, a day |
   | `BackupsKept` | So many of them stay | 14 |

   Only this file counts, never an environment variable.

   All of `Chat`, each with what it usually is:

   ```
   "Chat": {
     "MessagesAtOnce": 5,           so many quickly, 0 is no limit
     "SecondsBetween": 2,           then one each so many seconds
     "LongestMessage": 250,         in letters, 512 at most
     "SecondsUntilSameAgain": 20,   the very same words again
     "MuteAfterRefused": 10,        so many refused in a minute mute a player by itself, 0 is never
     "MuteMinutes": 5,              for so long
     "Lobby": true,                 whether everybody on the server can talk to each other
     "BlockedWords": [],            whole words, in any case
     "InvitesAtOnce": 5,
     "SecondsBetweenInvites": 10
   }
   ```

   The notes behind the lines do not belong into the file. Parties and matches can always talk among themselves, with the same limits. A change counts from the next start.

5. Open the port and start:

   ```
   sudo ufw allow 42200/udp
   sudo cp /opt/phylum/phylum-server.service /etc/systemd/system/
   sudo systemctl daemon-reload
   sudo systemctl enable --now phylum-server
   journalctl -u phylum-server -n 20
   ```

## Every day

Put `sudo -u phylum /opt/phylum/phylum-server` before each of these:

| Order | Does |
|---|---|
| `address` | Shows what players put in to join, such as `play.example.com`. It is no secret and does not end |
| `address full` | The same with the server's key in it, for whoever wants to be sure at the very first visit |
| `invite` | Makes a code for one player, good for 24 hours. It puts them on the whitelist |
| `waiting` | Who wants to join and is not on the whitelist |
| `allow NAME` | Puts them on it. If two have the same name, use the number that `waiting` shows, such as `allow @3` |
| `who` | Who is here right now |
| `players` | Everybody who has an account |
| `remove NAME` | Sends somebody home and takes them off the whitelist. On a public server they can come back |
| `ban NAME, DAYS REASON` | Such as `ban Silver Gecko, 7 insults others`. The player gets to read the reason. `forever` works in place of the days. The comma shows where the name ends: some have numbers in them |
| `unban NAME` | Takes all bans back |
| `mute NAME, MINUTES` | They write nothing in the chat for so long, also after coming back. `unmute NAME` ends it |
| `newcode NAME` | Gives somebody a new recovery code at their next visit, if they lost the old one but not their key |

- **The name of your server:** point a DNS record (type A) of your domain at the server and write the name into `Address`. No port is needed if it is 42200. Players' launchers
  remember the server's key at the first visit and warn if another one answers there later. So keep `profiles.json`, which holds that key, when you move the server.
- **Names prove nothing, keys do.** The first with a name on your server owns it. Somebody else who calls themselves the same is refused, or gets another name if you allow them.
- **Lost keys** (needs a launcher that has the pages for it): each player gets a recovery code at the first visit. With it they get their account back on another computer. You cannot see these codes. Without code and key,
  an account cannot be given back yet.
- **Public servers:** a banned player can make a new key and come back as somebody new. Only three new accounts a day from one internet address make that harder, but not impossible. When more than 120
  new players come within an hour, the next ones have to wait.
- **It crashes or hangs:** it starts again by itself within two minutes, and players just join again. What was won since
  the last save is lost. The end of the log stays as `logs/crash-….log` in the data folder.
- **Backups** hold the accounts, all progress and the server's key, so keep them private. With PostgreSQL the accounts are not in them: use `pg_dump` as well. They are on the same disk: copy them elsewhere now and then.
  To go back to one, stop the server and unpack it over the data folder. The pictures of heroes stand beside the packs in `backups/pictures`, each only once: copy them into
  `server/storage/creature_png`.
- **A new version:** stop the service, unpack the new pack over `/opt/phylum`, start it. Players need the same version of Phylum.
- **Another computer:** take the newest backup along, and `backups/pictures`. With the server's key in it, players' launchers know the server again.
