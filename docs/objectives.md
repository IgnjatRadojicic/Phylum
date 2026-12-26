# Objectives and medals

Every planet of the campaign starts with four goals, such as "Defeat all Darkspore on the planet". Each gives a
bronze, silver or gold medal, and the medals decide the chance of a rare item at the end
([missionend.md](missionend.md)).

## Where the rules are

The goals are the game's own scripts, `lua/objective_*.lua`. Each registers a table with
`nObjective.RegisterObjective(name, table)`:

| Entry | Called | Does |
| --- | --- | --- |
| `Init` (1) | When the level starts | Sets the numbers the goal shows, such as 0 of 7 |
| `HandleEvent` (2) | For each event the goal asked for in `handledEvents` | Counts |
| `ObjectiveStatus` (3) | Whenever the medal is needed | Gives 0 none yet, 1 failed, 2 bronze, 3 silver, 4 gold |

The server only decides when these run. `Objectives` keeps the numbers and medals and knows nothing of
Lua, so it has unit tests. `ObjectiveScripts` turns the scripts' tables into the functions it calls.

A goal keeps its own data in the private table of its context. Other scripts reach in with
`nObjective.CallFunctionInContext`, as picking up a quest crystal does.

## Which goals a planet has

`levelobjectives/<level>.xml` lists what the planet can have. The server leaves out goals that the level
cannot meet, such as "Access all obelisks" where there are none, and takes any four of the rest.

Four comes from films of the original: in 24 levels nobody gets more medals than that, or five where the time
objective came. Darkspin always takes "Collect dropped crystals", but the film of 2-2 shows four others and four
medals. The obelisk check comes from Darkspin. The game's own choice was made on EA's server, and nothing in the
client says how. "Damage Darkspore often" is in the films up to 4-1 and then never again, so an update of the
game took it out of the list before our version.

## The time objective

"Finish the level quickly" joins in the middle of a level: gold within 10 minutes, silver within 15, bronze within
20. Seven of the scripts have `timeObjectiveRequires`, which are those that can be done before the end. Once all of
these that the level has are gold, the server adds the time objective (`ObjectiveAdd`, 0x537bf0). The client shows
a clock at the top right for as long as it has that objective (0x423120), with the time from `GameState`: from the
start of the level to the death of its boss, where it stops.

The films show it in 1-1, 1-2, 2-1, 3-1, 4-1 and 6-3, the six levels that end with five medals. That gold is
needed, and not any medal, follows from them too: 1-3 ends with four medals and without the clock.

## Events

| Event | Slots |
| --- | --- |
| Damage | GUID 1 victim, GUID 2 attacker, float 3 amount, int 4 kind of damage |
| Death | GUID 1 victim, GUID 2 killer, int 3 the killer's player |
| Touched an obelisk or a health obelisk | GUID 0 the obelisk |

What a pet does counts for its player.

## Numbers are single precision

The game's Lua counts in 32-bit floats and ours in doubles. `0.95 * 100` is 95 in the first and 94.99 in the
second, which showed up as "94%". Numbers from the scripts go through a float before they are cut to whole ones.

## Quest crystals

`objective_LootCrystals` drops a crystal each time another 13.5% of the planet's enemies are dead. Bronze takes
3, silver 5 and gold 7. A crystal is loot to the client but not an item: clicking it runs its own ability,
`PickUpQuestCrystal`, which counts it.

## Planet affixes (not run)

The game's data also has effects for a whole planet: `default.LevelObjectives` lists helpful ones (enemies get stunned now
and then, power comes back, enemy projectiles are slow), minor ones (enemies heal, enemies are faster) and major ones
(heroes lose health, void zones, meteor showers). `default.AffixTuning` gives each group a chance by difficulty: none on
the first, 10% on the second, up to about 33%. Eleven scripts (`Affix_*.lua`) and spawn points on five maps go with it.

We do not know that the released game used them. The client has no message or page that would tell the player about one,
one of its texts is a note to finish it later, and Darkspin has nothing either. They stay off until someone finds footage.
