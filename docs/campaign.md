# The campaign

The game's own list of levels is `ChainLevels`: 72 of them, 24 planets in three rounds that get harder. That makes
18 worlds of four planets, 1-1 to 18-4. The rounds visit the planets in a different order. Level 0 is the tutorial,
which the list leaves out. `Campaign` reads it.

The installer does not know the names of the entries' fields:

| Field | What |
| --- | --- |
| `unk1` | The level |
| `unk2` | Film on the way there from the ship |
| `unk3` | Film on the way there from another planet |
| `unk4` | Film after it. Only 6-4 has one, the epilogue |
| `unk5` | What the ship says about it |

A film plays for a player who has not finished the level yet. That rule is Darkspin's.

## Going in

The level is there about two seconds before the heroes, in all films (0:32 to 0:34 in the tutorial's). Then the squad's first hero beams in, by the
game's own `DeployModifier` with a rank other than 1 (`character_entry_*`; `HeroDeploy`), and the client shows its map, health bar and first message.

A switch within the level: the hero on the field gets the game's `RecallModifier` (`HeroRecall`), which stops, holds and beams it out in half a second. Its script
then calls `DeployNextCreature`, and the next one comes with the `DeployModifier` of rank 1. A fallen hero is replaced at once.

What the level's markers place stands as they say, `rotDegrees` in degrees. We read them as radians once, and every obelisk faced somewhere else.

## A run

A run is all planets since the ship (`ChainRun`). Medals and deeds add up, and so do the items ([missionend.md](missionend.md)).
Going back to the ship ends it.

The account's `unlock_fuel_tanks` says how many planets fit into a run. Without an upgrade it is two (Darkspin's
number), then three and four. Five is the last upgrade and means without limit: the game's text for it is "chain
unlimited Darkspore Threat levels", and the client does not end a run at five (0x529726).

## Levels that are finished

A level that everybody in the match has finished comes on another map (`Instance::ChooseLevel`, `Campaign::DrawMap`): the
game's own tip says "Previously cleared Darkspore Threat levels will be on random planet sectors". Its number stays, and
with it the strength of the enemies. The client gets map and number apart, and picks neither: no code in it reads
`ChainLevels`. How the original drew is not known. Ours, by our choice, draws from the maps the players have been to,
each alike, and not the one they come from. The films, the voice and the kinds of enemy for the first time stay away.

Every fourth level ends with the planet's boss or with the map's captain (`Campaign::HasPlanetBoss`). The boss comes from
the level on where the story brings him in the same round. Films of the original show it: Merak on 5-4 and Polaris on
6-4, but a captain on 1-4 on Verdanth, though the player there had long met Orcus. That each round begins anew rests on
one player's report, a captain on 13-4 on Zelem's Nexus. The game's own function for a boss (0x9fe270) knows no such rule.

## Stars

After 18-4 comes 18-4 again with one star, then with two, and so on. The game calls it star mode. The record of the next
planet has the number 72 and the stars at 0x08, and the client writes the threat with them. Each star multiplies the
health of all but heroes by 1.2 (0x9e2430) and their damage by 1.05 (0x9e5a20), and adds 5% to the chance of an elite
(0x9fe7d0). The numbers are in `DifficultyTuning`. The account's `star_level` is the highest a player has finished. A run
from the ship begins without stars.

## Choosing a level

`Instance::ChooseLevel` picks the level and its layout seed together. The results page describes the next planet with
that seed, so its enemies are the ones the player meets.
