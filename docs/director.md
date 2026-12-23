# The spawn director

Fills a level with enemies as the heroes come to them. `EnemySpawner` runs it, `EnemyRoster` chooses the kinds, `EnemyDirector` decides what a spawn point gives, `EnemyGroup` fills a group, `SpawnPoints` keeps the places.

## Where it comes from

- **The client still has much of it**: the roster (0x9fc150, 0x9fc430), filling a group (0x9fd660, 0x9fba70), placing one enemy (0x9fb180), the horde group (0x9fdd50).
- **When** a point gives enemies was only on EA's servers. Their settings do ship, in the tuning file 0x3B01D7F6 of `ServerData.package`.
- **The settings' names** are not in the game, but a property's id is the hash of its name (FNV, lower case). The names in `directortuning.h` were found by hashing likely words until they matched, and each fits its value and its neighbours. `wandererFirstSpawnChance`, 0.18, is 0xE05BBC10, for example.
- What an enemy costs is `challengeValue` in its NonPlayerClass. The installer's parser leaves it out; `scripts/challenge_values.py` writes it.

## Kinds

One run uses 3 kinds of minion and 3 of special, which the client shows on the mission screen. Each comes from the level's own config, the planet's or the creature type's (`primaryType`, and `secondaryType` from difficulty 25). Three sections, A to C, each use 2 of the minions and 1 or 2 of the specials. A marker set's name gives the section, or else the nearest wanderer point does.

## Points

A point counts once, when a hero comes within 50 (`directorSpawnRadius`).

| Point | Gives |
| --- | --- |
| Wanderer | At 18%, then 25% until one comes: one minion, and in 1 of 5 cases two to four. 1 in 100 is a special |
| Spike | A group for 80 challenge points, for 40, or none |

A group's cost is the sum of its members' challenge, times 1 + 0.2 for every member before the last. It has at most 15. Up to 0, 1, 2 or any number of specials come first (30%, 50%, 15%, 5%); after 4 minions the next section's join, after 8 all.

A spike is big, half as big or skipped by the last two and by whether the squad does well: 60% health or more (`directorDoingWellPercent`). Doing well, it is never skipped.

## Approximate

- That a point counts at `directorSpawnRadius`, and that "doing well" means health: from the names only.
- The order of big, half and skipped spikes, and that half is half: Darkspin's, which cites a talk by EA.
- Spike points within 20 of each other are one fight. The alternatives of one fight have from 1 to 12 points in the data, which would differ far too much otherwise.
- Agents never come: the client only wants them with two players or more.
- Elites are missing. They start at difficulty 5 (minions) and 13 (specials), so 1-1 has none.
- Hordes are missing.
