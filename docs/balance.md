# Balance

Values that differ from the game's own data, by the project owner's choice. The game's files stay as they are: `ScriptBalance` lays
these over the scripts, `DataBalance` over the other data. `--check-scripts modifiers` looks whether they are in place. Three
values are for Onslaught, Invasion and Apocalypse.

## Heroes

| What | In the game | Here |
| --- | --- | --- |
| Curse of Weakness (Jinx) | Enemies take 50% more damage | 25% |
| Sporogenesis (Tork) | Heals 6 a second | 3 for each debuff it removes, 12 at most, nothing without one |
| Shield in Overdrive (Titan) | 30, and a quarter of the energy resistance above 100 | 25, and a third |
| Entangling Rush (Arborus) | Hits from 2 away | 3 |
| Dazing Shot (Titan) with the item of rank 7 | Enemies near the target get half the bonus of his stats | The full bonus |
| Taunts | Worth 100 threat, Titan's 1,000 | The taunting hero comes first, whatever others did |

**When a taunt ends,** what it gave is taken away again (`ThreatList`), and what the hero did meanwhile stays. In the game's own rule
nothing could take threat away, so each taunt left its 100 behind. If the hero was swapped out, it is taken from the one who came in.

## Enemies

| What | In the game | Here |
| --- | --- | --- |
| Orcus, ground slam | Every 25, 20, 15 s | 25, 22.5, 20 s |
| Orcus, blows | 14-20 | 14-20, 18-24, 24-30 |
| Orcus, shield | 75, 90, 100% | 75, 80, 90% |
| Orcus' minions, blows | 2-5 | 2-5, 4-8, 6-12, and they reach a little farther |
| Citadel's boss, chance of help | 20, 25, 30% | 20, 20, 25% |
| CitadelSpecialTwo, stun | 0.1, 1.5, 3 s | 0.1, 1.5, 2 s |
| Scope's burning | Every 4 s, for 6, 8, 10 s, 4 a tick | Every 8 s, for 6 s, 4, 4, 7 a tick |
| Scaldron monk's firebomb | 5 ticks, up to 2, 3, 4 at once | 4 ticks, up to 2, 3, 3 |
| Thorns (elites) | Give back 20, 35, 50%, more with damage buffs | 20, 30, 40%, whatever the buffs |
| VerdanthSpecialThree, health | 140 | 110 |
| CitadelBasicGunner in Apocalypse | 20 health, 800 energy resistance | 18 and 680 |
| Speed in a fight, Apocalypse | CitadelBasicSuicide 8, CitadelSpecialTwo 10 | 7.5 and 8.5 |
| More elites for each star | 5% | 1% |
| Haunts and the Nomads' pets | Count as minions | As larger enemies: they give more Overdrive |

## Rewards

The chance of rare and epic items at the end: a gold medal counts 5 instead of 6, each further planet in a row 5 instead of 4.

Three unique weapons (suffixes 10094 to 10096) make effects last 8, 8 and 12% longer. In the game they shorten channelling by
12, 12 and 24%.

## What the player sees

The game works out its texts from its own files. So it goes on saying 50% for Jinx's curse, and a flat heal for Tork's spores.
