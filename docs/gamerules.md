# Game rules

What the host of a server can change about the game. Without a word from the host, everything is as in the original. Heroes and their abilities cannot be changed: the game shows
its own numbers for them, which would then be wrong.

In `appsettings.json`, for all fleets and for single ones by their number. Only what is different has to be there:

```
"Rules": { "Experience": 2, "Welcome": "Have fun" },
"FleetRules": { "2": { "EnemyHealth": 1.5, "EnemyDamage": 1.5, "Dna": 2 } }
```

A fleet with a value of its own takes that one in place of the server's, and does not multiply the two. A change counts from the next start.

| Rule | Usually | From, to | Means |
|---|---|---|---|
| `Experience`, `Dna` | 1 | 0, 100 | Factors. 2 is twice as much |
| `ItemChance`, `CrystalChance` | 1 | 0, 20 | How likely an item or a catalyst drops |
| `ItemRarity` | 1 | 0, 10 | How likely an item is uncommon, rare or epic |
| `RunRewards` | 1 | 0, 10 | How likely the rewards after a run are rare or epic |
| `DailyBonus` | true | | Better rewards once a day |
| `EnemyHealth` | 1 | 0.1, 100 | |
| `EnemyDamage` | 1 | 0, 100 | And what they heal |
| `GroupSize` | 1 | 0.25, 3 | How strong a group may be together. It never has more than 15 |
| `Wanderers` | 1 | 0, 4 | How often a few enemies wander about |
| `PartyStrength` | 1 | 0, 3 | How much of what enemies gain with more players. 0: four have it as easy as one |
| `Elites` | 1 | 0, 50 | How often |
| `EliteFirstLevel` | 0 | 0, 72 | From which level on: 1 is 1-1, 5 is 2-1. 0 is as in the game, minions from 2-1 and specials from 4-1 |
| `EliteTraits` | 0 | 0, 3 | So many more for each elite |
| `HordeWaves` | 0 | -3, 10 | So many more waves. There is always one, and in the last fight of a level two, as its captain comes with the last but one |
| `HordeStrength` | 1 | 0.25, 3 | |
| `HordePause` | 1.8 | 0, 60 | Seconds between waves |
| `Orbs`, `OrbHealing` | 1 | 0, 10 | How many, and how much each gives |
| `Revivals` | 3 | 0, 50 | Orbs in a level that bring a hero back |
| `RevivalDelay`, `RevivalKills` | 30, 20 | 0, 600 and 0, 200 | Such an orb comes so many seconds and enemies after the death |
| `Pvp`, `PvpBots` | true | | |
| `PvpDna` | 1 | 0, 100 | |
| `PvpCountdown`, `PvpRest` | 9.17, 5 | 6, 60 and 1, 60 | Seconds before and after a round. The game's own film of the countdown needs 5.17 |
| `SkipTutorial` | false | | New players begin on the ship, with what the tutorial is worth |
| `StartDna` | 0 | 0, 1000000 | |
| `EverythingUnlocked` | false | | New players have all heroes, level 100 and 10 million DNA |
| `Welcome` | | 200 letters, fewer with letters that are not English | Everybody reads it once when they arrive |

Some hordes have a number of waves or a strength of their own in the level, such as those of the tutorial. Those stay as they are.

The door refuses saves that nobody can have won. Where a rule gives more, it takes more.

## How it works

`GameRules.cs` in the launcher has the names, what is usual and the limits. `ServerConfig.cs` writes each into the game server's `config.xml` as `RULE_Name`. `GameRules::Read`
(`gamerules.cpp`) reads them once at the start and brings them back into the same limits. A test compares the two lists. To add one: a line in each, and its place in the game.
