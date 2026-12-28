# The end of a mission

What happens from the boss's death until the player is back on the ship.

1. The boss dies. The client shows "Return to ship" ten seconds later ([director.md](director.md)).
2. The player clicks it, and the client sends PlayerStatusUpdate `0x20`. If the last hero falls before that, the level is won all the same and
   the results come at once. That is our choice: how EA's servers saw it is not known.
3. The hero beams out with the game's own `BeamOutModifier`, which ends in `nGameObject.UndeployPlayerObject`. Half a second
   after the last player's hero the level stands still, the server sends the medals and the results, and the clients go to the
   results room.
4. The room asks for its record (ChainPlayerMsgs `0`) and gets it with the countdown.
5. "Collect reward" is ChainPlayerMsgs `2`, and the rewards screen then asks for its own record with `4`. That is
   when the items are rolled and saved. Asking again gives the same ones.

`MissionEnd` runs these steps.

**With several players** each returns when they like. The others play on and may still fight and pick things up: DNA goes to
everybody, also to those on the ship, and so does an item: each gets their own copy, whoever picks it up (our own rule).
A crystal goes to who takes it, since it takes up a place in their grid. The results come for all at once, when everybody
is back or has no living hero, or two minutes after the first one returned: then the server brings the rest in. It tells them
in the chat every ten seconds from 90 on, and more often at the end. Those who wait are told the same time. The client has nothing for those who wait: they look at the place they left from.
How the original did this is not known. Each going alone is Darkspin's way; the two minutes are ours (`Countdown`, also used for
those who keep a party waiting before a level).

6. "Continue" shows the next planet with its enemies and the squads, and "Continue" there is ChainPlayerMsgs `1`,
   the same as before a first mission. `Instance::FlyOn` then replaces the world (objects, scripts, level) and
   keeps the players, their crystals and overdrive, and the connection.

The countdown is 150 s, on this page and before a first mission (footage), and ends nothing. At 0 the client waits for the server, and its page still works. The server is not told
which page or squad is on the screen, so it leaves the choice to the player.

See [campaign.md](campaign.md) for how many planets fit into a run.

## The results record (ChainVoteMsgs, 0x151 bytes)

| At | What |
| --- | --- |
| 0x00 | Hash of the planet that is offered next, 0x04 its number, 0x08 its stars |
| 0x0C | Seconds left, a float |
| 0x10 | Planets completed since the ship. Not 0 means "show results" |
| 0x11 | Six enemies and two bosses of the next planet |
| 0x39 | Film to the planet from the ship. The client waits for it to end |
| 0x45 | What the ship says about the planet. Only for a player who has just finished the one before it |
| 0x49 | How many planets the ship may fly to in a row, 5 for any number, 0 when it has to go home ("Ship engine upgrade required") |
| 0x51 | Number of the completed planet |
| 0x55, 0x65 | DNA and XP for each of four players |
| 0x75 | A row for each player, all planets so far |
| 0xD9 | Film after the completed planet, instead of the one at 0x39 |
| 0xE5 | Seconds the planet took, 0xE9 its hash |
| 0xED | A row for each player, this planet only |

A row is 25 bytes: the player's number, kills, an unknown number, and four floats for damage done and taken and
healing done and received. The page prints the floats with every digit, so the server rounds them.

## The rewards record (ChainCashOutMsgs, one byte 0 and then 0x2C8 bytes)

| At | What |
| --- | --- |
| 0x00 | Planets completed |
| 0x04 | DNA, 0x14 XP before, 0x24 XP after, 0x34 gold, 0x44 silver, 0x54 bronze: each for four players |
| 0x64, 0x74 | Percent chance of a rare item and of an epic one |
| 0x84 | Whether each player has the daily bonus |
| 0x88 | Four items of 0x24 bytes for each player: +8 part, +C suffix, +10 prefix, +14 second prefix, +18 level, +1C rarity, +20 roll |

**A player without an item freezes the client.** It takes a player whose first item is empty for nobody (0x407ec9)
and leaves that player's level unset. The screen's script then counts up to a number that was never written.

## Which items

- **How many:** one for each planet since the ship, four at most.
- **Level:** ten for each world plus the planet's number, six more on a world's last planet, otherwise one more for
  each further planet of the chain. The client works out the same number for its button ("LVL 11" after 1-1).
- **Daily bonus:** the first reward of a day has better odds, by the same script. The account keeps the time of the last
  one (`cashout_bonus_time`, which the client reads too), and it is back after 22 hours: the countdown of the game's web page has the 79200 seconds.
- **Rarity:** the game's own `lua/LootRules.lua` turns medals into percentages. A gold medal is worth 6, silver 3
  and bronze 1. Each reward is a unique item, a roll from 1 to 100 makes it rare or epic, and the screen shows it.
- **The item:** a part from `lootrigblock` that is allowed at the level, a suffix that suits it, one prefix if it is
  rare and two if it is epic.

The odds, the level rule and the matching of the pieces are the game's (see [loot.md](loot.md)). A rare item is five
levels higher and an epic one ten.
