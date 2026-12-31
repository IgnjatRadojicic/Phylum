# Hosting a server that is always on

A server for a Linux computer that is always on, such as a rented one. Players join it by its name, such as `play.example.com`. Each gets an
account at the first visit, and what they win stays on that server.

**Not for strangers yet.** The whitelist is the usual setting: keep it until the tests for public servers are done.

## How it is built

The server runs in [Docker](https://docs.docker.com/engine/install/) containers. That is the only way, because it keeps the risky part away from the valuable one:

- **The door** is the only container that the internet reaches. It has the accounts, the server's key, the bans, all progress and the backups.
- **A fleet** runs one game server for up to 16 players. It has no network at all, cannot change its own programs, and holds only copies of the saves of those who play
  there, in memory. It reaches nothing but a socket file to the door, and each fleet has its own, so none can pose as another. If one crashes, only its players go home, and it starts again by itself.

- **The panel** is your page in the browser, where you look after the server. It has none of the door's files.
- **The switch** turns the server on and off for the panel. It is the only one that may talk to Docker, so it has no network and knows no other word.

With more than one fleet, players choose in the launcher where they want to go.

## What it needs

- 64-bit Linux with Docker Engine 28 or newer and its compose plugin. In older ones, others in the same local network could reach the panel
- One open UDP port, 42200. No other port is for the outside
- About 1 GB of disk, and what players bring. Measured: the door takes 80 MB of memory and a fleet 30 to 90 MB

## Setting it up

**The file below is not on Releases yet.** Until it is, build the server [from the source](#from-the-source).

1. On **the computer that has Darkspore**, download the package from [Releases](https://github.com/IgnjatRadojicic/Phylum/releases) and unpack it: `phylum-server-….zip` for Windows,
   `phylum-server-….tar.gz` for Linux.
2. On Windows, double-click `setup.cmd`. On Linux, run `./setup.sh`.
3. Say where the server should run: on another computer that you sign in to with SSH, such as `root@203.0.113.7`, or with Linux on this one.

The script does the rest:

- It looks for Darkspore, Phylum and SSH here, and for Docker, room on the disk and the port on the server. What is missing it offers to install, and asks before each.
- It takes what the server needs out of your copy of the game and copies it over, one file of 53 MB, and only the first time. Do not give this file to others: it comes from the game.
- It asks for the name, the address, who may join and the number of fleets.
- It downloads the server's programs, starts them and tells you the address for your players and the way to [the panel](#the-panel). `compose.yaml` names each program by its fingerprint, so you get
  exactly those of this version. The server starts again by itself after a restart of the computer.

Your password for the server goes to SSH alone: neither the script nor Phylum sees it. By hand it works as well: copy the folder to the server, make the file on the other computer with
`Phylum --server-files phylum-game-data.tar.gz`, put it into the folder, and run `./setup.sh` there.

To see for yourself that a file was built by GitHub from this code: `gh attestation verify phylum-server-0.2.0.tar.gz --repo IgnjatRadojicic/Phylum`.

**About your firewall:** Docker opens the port itself, past `ufw`. So `ufw` neither has to allow 42200 nor can it close it. To close it, stop the server. A firewall of your provider,
outside the computer, works as always: open UDP 42200 there.

**At a cloud provider,** programs on the computer can ask the provider about it at `169.254.169.254`. The fleets cannot, and the door does not need to either. This keeps it away until the next restart
of the computer: `sudo iptables -I DOCKER-USER -d 169.254.0.0/16 -j DROP`.

## The settings

The panel can change nearly all of them. By hand they are in `data/appsettings.json`, and count after `docker compose up -d --force-recreate door`, which sends everybody home first, with their progress.

| Setting | Means | Usually |
|---|---|---|
| `Name` | What players see | `Phylum Server` |
| `Entry` | `Whitelist`: only players you allow, or who bring a code. `Public`: everybody with the address | `Whitelist` |
| `Guests` | So many in each fleet, 16 at most | 16 |
| `FleetNames` | What players see in the list, such as `["Alpha", "Omega"]`. The others are called "Fleet 3" and so on | |
| `Address` | The server's address or domain, for the codes | |
| `Database` | `Sqlite`: one file, nothing to set up. Or `PostgreSql` | `Sqlite` |
| `Connection` | Only for PostgreSQL: `Host=localhost;Database=phylum;Username=phylum;Password=…` | |
| `HeroEditsPerHour` | How often a player may edit heroes. Each time stores two pictures. 0 is no limit | 30 |
| `PicturesMegabytes` | Room for the pictures of all heroes that players have changed. When it is used up, newly changed heroes get their original look | 5000 |
| `WatchJumps` | The log tells when somebody's hero is suddenly far away. That is a changed game or a very bad line, so nothing is done about it | `true` |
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

`Rules` and `FleetRules` change the game itself. [gamerules.md](gamerules.md) lists all of them, and the panel has a page for them.

What concerns the containers goes into a file `.env` beside `compose.yaml`, one per line:

| Setting | Means | Usually |
|---|---|---|
| `COMPOSE_PROFILES` | How many fleets there can be, up to `fleets-8`. For three: `fleets-3`. All of them run at first, and the panel can let fewer run | one fleet |
| `FLEET_MEMORY`, `FLEET_CPUS` | The most that one fleet may take. 0 processors is no limit, and then all fleets share them evenly | `1536m`, 0 |
| `DOOR_MEMORY`, `DOOR_CPUS` | The same for the door, which goes first when all want to work | `1g`, 0 |

## The panel

It is at `http://localhost:42280`, only on the computer that the server runs on. If that is a rented one, let SSH bring it to yours, and open the same address there:

```
ssh -L 42280:localhost:42280 YOUR_SERVER
```

At the first visit you make your account. It needs the code that the panel has written into its log, so that nobody else can be first:

```
docker compose logs panel
```

You also need an app for sign-in codes on your phone, such as Aegis or Google Authenticator. Keep the ten emergency codes that you get: each lets you in once without the phone.

- **Off, on, restart:** for the door and all fleets together. Everybody gets their progress first. A server that you turned off stays off after a restart of the computer.
- **The logs** of the door and each fleet, as they come. Only for admins, because they tell who came when, and from which address.
- **The console** takes the orders from [Every day](#every-day), without anything in front of them.
- **The players:** who is here, who waits to join, who is banned, muted or was kicked lately, sorted as you like. Each has a page with their level, time played and other numbers, notes, what was
  done about them and by whom, and what they had before. Kicking, muting, banning and the whitelist are there as well.
  - A kick is not a ban: you choose whether they may come back at once, after 10 minutes or after an hour. They stay on the whitelist. A second kick never shortens the first.
  - When somebody was online is shown to admins only, and deleted after 90 days. In a backup it stays for as long as you keep that one, and in a folder `before-restore-…` until you delete it.
    Moderators see who is here now, and when somebody was here last.
- **Heroes and items** of a player, on their page, with the pictures from your own game. An admin can unlock and lock heroes, grant items and hero picks, and take items out of the bag. Moderators only see them.
  - The player reads about it in the chat. Items come at once in a level, and on the ship as soon as the hero editor is opened. A hero shows after the next sign-in, because the game asks for its heroes only then.
  - If the player is away, it waits for them. Until then you can withdraw it. A hero is not locked during a level but after it, and nobody loses their only hero.
  - Each change is done once, even if the server crashes in the middle. Who did it is in the player's history and in the diary, and before something is taken, what they had is kept under "Earlier progress".
- **The game rules:** rewards, enemies, elites, hordes, orbs, PvP and new players, for all fleets or for one.
- **The daily restart** is under Settings, at a time of your own clock. Players are told in the chat 10, 5 and 1 minute before. A server that is off stays off.
- **The settings:** all of `appsettings.json` but the database. They can be changed while the server is on, and count after a restart. The panel keeps what was there in
  `data/appsettings.before.json`, and notes that you wrote between the lines are only in that one afterwards.
- **The number of fleets** is under Settings, up to as many as `COMPOSE_PROFILES` in `.env` allows. It counts after a restart, and stays so when the computer restarts. `docker compose up -d` starts all of them
  again, until the next restart from the panel.
- **The backups:** makes one now, and goes back to an earlier one. The server restarts for that, and makes a backup of how it was first, so that you can undo it. The same is also in a folder `data/before-restore-…`, which you can delete when all is well. This needs a server that is on: if it
  does not start at all, go back [by hand](#every-day). Backups cannot be downloaded in the panel, because the server's own key is in them.
- **Users:** makes links for moderators, and removes them. A moderator turns the server on and off, looks after the players and gives orders, but gets neither the logs, the settings, the game rules, the backups nor the users.
  They have to give a reason for each kick and ban, can ban for 30 days at most, and cannot lift a longer ban of yours. They can put somebody on the whitelist, but not take them off.
- **The diary** shows who did what.
- **Signing in** lasts for a day at most, and signing out counts for all browsers at once. Each code from the phone works once.
- **Password or phone lost:** remove a moderator under Users and send a new link. For yourself, `docker compose exec panel phylum-panel forget NAME` removes the account. Then open the panel, and there is
  a new code in its log.
- **Backups of the panel:** `panel-data` has the accounts and the diary, `panel-keys` what the phones' secrets are encrypted with. Keep the two apart, or whoever finds one has both. Without
  `panel-keys` nobody gets in with the phone any more, only with an emergency code.
- `PANEL_PORT` in the file `.env` changes the port.

To change how the panel looks: the page is in `launcher/src/Phylum.Panel.Web` (React, Tailwind CSS and TanStack Query; its README tells what is where). `npm ci && npm run dev` in there shows each change at once, with the data of a panel that runs on the same computer. The containers' build makes the page by itself, so a host needs none of that.

### The panel over the internet

Usually nobody but you reaches the panel, and that is the safest. If moderators should open it in their browser without SSH, you need a domain, and the ports 80 and 443 have to be free
and open in your provider's firewall.

1. Point a DNS record (type A) such as `panel.example.com` at the server.
2. Write into `.env`, with the profile `web` behind the one for your fleets:

   ```
   COMPOSE_PROFILES=fleets-3,web
   PANEL_DOMAIN=panel.example.com
   ```

3. `docker compose up -d`. It gets a certificate by itself and renews it. `docker compose logs web` tells how that went.

The sign-in page is then open to everybody. So whoever comes this way has to wait after eight wrong tries, the very first account cannot be made there, and everything else works only with
HTTPS. The way through SSH stays open. To close the other one, take `web` out of `.env` again and run `docker compose up -d --remove-orphans`, then `docker compose rm -sf web`.

### A moderator

Under Users, make a link and send it to the moderator, best in a message that only they can read. It works once and for 24 hours, and they set up their own password and phone with it.

**They also need a way to the panel.** With a domain, the link is all they need. Without one, the panel is open to nobody from outside. Do not give them your own SSH access: that is the whole computer. This makes one that leads to the panel and to nothing else:

1. The moderator makes a key with `ssh-keygen -t ed25519` and sends you the file that ends in `.pub`. The other one stays with them.
2. On the server, with the content of that file in place of `KEY`:

   ```
   sudo useradd --create-home --shell /usr/sbin/nologin moderator
   sudo install -d -m 700 -o moderator -g moderator ~moderator/.ssh
   echo 'KEY' | sudo tee -a ~moderator/.ssh/authorized_keys
   sudo tee /etc/ssh/sshd_config.d/moderator.conf <<'END'
   Match User moderator
       PasswordAuthentication no
       AllowTcpForwarding local
       PermitOpen localhost:42280
       AllowStreamLocalForwarding no
       AllowAgentForwarding no
       X11Forwarding no
       PermitTTY no
       ForceCommand /usr/sbin/nologin
   END
   sudo sshd -t && sudo systemctl reload ssh
   ```

3. The moderator leaves this running, and opens the link: `ssh -N -L 42280:localhost:42280 moderator@YOUR_SERVER`

When somebody is no longer a moderator, take their line out of `authorized_keys` first, and then remove them in the panel.

For what the panel has no page for yet, there are these orders:

## Every day

Put `docker compose exec door phylum-server` before each of these, in the folder with `compose.yaml`:

| Order | Does |
|---|---|
| `address` | Shows what players put in to join, such as `play.example.com`. It is no secret and does not end |
| `address full` | The same with the server's key in it, for whoever wants to be sure at the very first visit |
| `invite` | Makes a code for one player, good for 24 hours. It puts them on the whitelist |
| `waiting` | Who wants to join and is not on the whitelist |
| `allow NAME` | Puts them on it. If two have the same name, use the number that `waiting` shows, such as `allow @3` |
| `who` | Who is here right now |
| `fleets` | Who is in which fleet |
| `players` | Everybody who has an account |
| `remove NAME` | Sends somebody home and takes them off the whitelist |
| `kick NAME, MINUTES REASON` | Sends somebody home, such as `kick Silver Gecko, 10 insults others`. They can come back after 0, 10 or 60 minutes and read the reason |
| `ban NAME, DAYS REASON` | Such as `ban Silver Gecko, 7 insults others`. The player gets to read the reason. `forever` works in place of the days. The comma shows where the name ends: some have numbers in them |
| `unban NAME` | Takes all bans back. Whoever was kicked can come back at once |
| `mute NAME, MINUTES REASON` | They write nothing in the chat for so long, also after coming back. The reason is only for you. `unmute NAME` ends it |
| `unlock NAME, HERO` | Such as `unlock Silver Gecko, Blitz Alpha`. `lock` takes the hero from them again |
| `grant NAME, pick` | The player chooses a hero, as after a level up. `grant NAME, item NUMBER LEVEL RARITY` gives an item, `grant NAME, named NUMBER LEVEL RARITY` one of the 30 newer unique items by its name: the panel is easier for both |
| `take NAME, item NUMBER` | Takes one of their items. The panel shows them |
| `note NAME, TEXT` | Writes something down on the player's page in the panel. Players cannot read it |
| `earlier NAME` | What somebody had before their last visits, with numbers |
| `restore NAME, NUMBER` | Gives them back one of those. What they have now is kept, so you can undo it |
| `say TEXT` | Everybody who is here reads it in the chat |
| `newcode NAME` | Gives somebody a new recovery code at their next visit, if they lost the old one but not their key |

- **The name of your server:** point a DNS record (type A) of your domain at the server and write the name into `Address`. No port is needed if it is 42200. Players' launchers
  remember the server's key at the first visit and warn if another one answers there later. So keep `data/profiles.json`, which holds that key, when you move the server.
- **Names prove nothing, keys do.** The first with a name on your server owns it. Somebody else who calls themselves the same is refused, or gets another name if you allow them.
- **Lost keys** (needs a launcher that has the pages for it): each player gets a recovery code at the first visit. With it they get their account back on another computer. You cannot see these codes. Without code and key,
  an account cannot be given back yet.
- **Public servers:** a banned player can make a new key and come back as somebody new. Only three new accounts a day from one internet address make that harder, but not impossible. When more than 120
  new players come within an hour, the next ones have to wait.
- **A fleet crashes or hangs:** it starts again by itself within seconds, and its players just join again. At most the last 20 seconds are lost. The end of its log is in
  `docker compose logs fleet-1`, and `fleet-2` for the second. A fleet that was broken into could write anything there, so look at it with `docker compose logs fleet-1 | cat -v`.
- **Somebody's line breaks:** the game server keeps their place for five minutes. After that it lets go of them, and the level that they were in goes on without them.
- **A save that cannot be true,** such as a million DNA at once, is refused, and the old one stays. The log says so, and what was refused is in `data/refused-saves`. A fleet that was
  broken into could do that.
- **The disk is full:** the door tries again each second and tells it in the log. Make room before you stop it, or the last progress is lost.
- **Backups** are in `data/backups` and hold the accounts, all progress and the server's key, so keep them private. With PostgreSQL the accounts are not in them: use `pg_dump` as well. They are on the same disk: copy them elsewhere now and then.
  The panel can go back to one. By hand, use its name from that folder. What was there until then is put into a folder `before-restore-…`, so you can undo it. Do not unpack it by hand:

  ```
  docker compose stop door
  docker compose run --rm --no-deps door restore-backup phylum-20270103-040000.zip
  docker compose up -d
  ```
- **The game's data once more,** such as when a new version of the server needs more of it: on the server, `docker compose down` and delete the folder `game-data` (it belongs to the server's user, so with `sudo`).
  Then delete `phylum-game-data.tar.gz` on both computers (with Windows also `set-up-before.txt` beside the script) and run the setup script again. Progress and settings are not in that folder.
- **A new version:** download the new package, unpack it over the old one and run the same script again. Everybody is sent home first, and settings and progress stay. Players need the same version of Phylum.
- **Another computer:** take the newest backup along, and `backups/pictures`, and go back to it there. With the server's key in it, players' launchers know the server again.

## From the source

To try something of your own, build the containers yourself. That takes 5 to 15 minutes and 4 GB of memory, so better on your own Linux computer than on a small server:

```
git clone https://github.com/IgnjatRadojicic/Phylum.git
cd Phylum/docker
docker compose build
docker compose run --rm -v "$HOME/.steam/steam/steamapps/common/Darkspore:/game:ro" setup
docker compose up -d
```

`docker/package.sh` makes the same small file as on Releases out of them.
