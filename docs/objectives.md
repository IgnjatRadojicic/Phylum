# Objectives and medals

Every planet of the campaign shows five goals, such as "Defeat all Darkspore on the planet". Each gives a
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
cannot meet, such as "Access all obelisks" where there are none, and takes five of the rest. "Collect dropped
crystals" is always among them when it is possible.

How many are shown, the crystals and the obelisk check come from Darkspin. The game's own choice was made on
EA's server, and nothing in the client says how.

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
