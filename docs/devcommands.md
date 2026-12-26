# Development commands

Commands that make testing quicker. They are off by default; turn them on in the server's `config.xml`:

```xml
<config key="DEV_COMMANDS" value="true" />
```

Type them in the game's chat with `!` in front (`!god`), or send them from the same computer:

```
curl --data "tp BossSecurityTeleporter" http://127.0.0.1/dev/command
```

Use the port of `SERVER_HTTP_PORT`. Requests from other computers are refused, and in the chat only the one who made
the match can give commands. Friends who join through the launcher can give none. Still leave them off on a server that others play on.

| Command | What it does |
|---|---|
| `god [on\|off]` | Hits land on heroes, with their numbers, threat and flinches, but take no health |
| `tough [TIMES]` | The squad has that many times its health, 10 without a number. Hits, healing by share, swapping and death work as always, only later; flinches are rarer, as they go by the share of health lost. `tough 1` ends it |
| `free [on\|off]` | Casts cost no power and have no cooldown |
| `freeze [on\|off]` | Enemies stop thinking; one that is already walking finishes that walk |
| `heal` | The whole squad to full health and power, the dead too |
| `tp X Y Z` | The hero to that place, or the nearest one that can be stood on |
| `tp NAME [N]` | The hero to the Nth object with that in its name |
| `kill [RADIUS]` | Kills every enemy, or those within the radius, as a hit would (orbs, hordes and doors follow) |
| `hurt PERCENT [RADIUS]` | Takes that share of their full health from every enemy, or those within the radius, but never to death. For bosses that change with their health |
| `spawn NOUN [COUNT]` | Up to 12 creatures around the hero |
| `modify MODIFIER` | Puts a modifier on the nearest enemy, by its script name. `EliteCreateModifier` makes it an elite |
| `drop item\|crystal\|dna\|revival [COUNT]` | What an enemy of this level could drop, beside the hero. `revival` is the orb that brings a dead hero back |
| `unlock` | All abilities, crystals and Overdrive, which a new player gets on the first levels |
| `use` | Goes to the nearest obelisk, switch or item that is not used up, and uses it |
| `where` | The hero's place and the nearest enemies, with those that cannot be touched yet or do not hold a teleporter shut |
| `find NAME` | Objects with that in their name |
| `help` | The list |
| `as NAME COMMAND` | The command for the hero of that player, such as `as friend where`. Without it, it is for the player with the lowest account number. Only for names without a space, spelled exactly |

`god`, `free` and `freeze` flip without `on` or `off`, and end with the game. Each command leaves a `DEV` line
in the script log, so a log shows when a run was helped. A new command is a method of `DevCommands` and a line in
its table. `!lua`, `!packet` and `!debug` are older and only work in the chat, with the setting on. `!lua` runs any code
on the server's computer.

## Faults that raise no error

With the setting on, the server also looks at itself once a second (`SelfCheck`) and writes what it finds to the script
log as `WRONG`, once for each object:

| | What it means |
|---|---|
| `not-found-by-searches` | No search finds it, so nothing can hit it and no teleporter sees it |
| `off-the-ground` | A living creature stands over 2 beside the walk map, or over 4 above or below it |
| `impossible-health` | More health than its most, or none that is a number |
| `corpse-stays` | An enemy lies dead for 45 seconds |

All but the last must hold for four looks in a row, since a jump or a throw looks wrong for a moment.
