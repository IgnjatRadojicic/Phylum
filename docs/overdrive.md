# Overdrive

The bar beside the squad fills from kills. Full, the player can start Overdrive: for a few seconds the hero is stronger and casts for free.

## What happens

1. The client sends action command 6, only while the bar is full and no Overdrive runs (0x4df380, 0x9c29f0).
2. The server runs the game's `Overdrive` ability. It holds the hero, plays `overdrive_initiate` and calls `nPlayer.StartOverdrive` after 0.3 seconds. The reply has to name an ability the client knows, because it looks the id up without a null check (0x4d64d0).
3. `StartOverdrive` (0x9c34e0, our `SquadOverdrive`) marks the player active, ends the hero's own passive, gives it `OverdriveModifier`, and then gives it the passives of all three heroes of the squad. Its own starts afresh, because some passives are stronger in Overdrive and look at it when they start.
4. The bar drains. Once it is empty, the modifier's script sees `IsOverdriveActive` turn false and ends.

The client is told through the player update: field 10 is the energy, field 11 whether it runs.

## Numbers

| What | Value | Source |
| --- | --- | --- |
| Full bar | 420 | tuning file 0x3b01d7f6 in `ServerData.package`, property 0xee25ee0b |
| Drain | 70 a second, so 6 seconds | the same, property 0xd549e2e3 |
| Start of a level | 0 | the same, property 0x97ce498d |
| Free casts, half damage taken, +20% attack speed, 40% shorter cooldowns, immunities | | `modifier_overdrive.lua` |
| Energy for a kill | 5 for a minion, 20 for a larger enemy | **a guess**, Darkspin's. Nothing in the client adds to the bar, so the original amounts were only on EA's servers |

`OverdriveBuildup` raises what a kill gives. The modifier adds 1.5 to it, so kills made during an Overdrive make it last longer. `OverdriveDuration` slows the drain.

## Approximate

- How the passives go back at the end is not in the client. The borrowed ones end and the hero's own starts afresh.
- An Overdrive ends when its hero dies or leaves the field.

Set `TEST_FULL_OVERDRIVE` to `1` in `config.xml` to start a level with a full bar.
