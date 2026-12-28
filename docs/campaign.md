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

## A run

A run is all planets since the ship (`ChainRun`). Medals and deeds add up, and so do the items ([missionend.md](missionend.md)).
Going back to the ship ends it.

The account's `unlock_fuel_tanks` says how many planets fit into a run. Without an upgrade it is two (Darkspin's
number), then three and four. Five is the last upgrade and means without limit: the game's text for it is "chain
unlimited Darkspore Threat levels", and the client does not end a run at five (0x529726).

## Choosing a level

`Instance::ChooseLevel` picks the level and its layout seed together. The results page describes the next planet with
that seed, so its enemies are the ones the player meets.
