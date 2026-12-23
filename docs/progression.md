# Experience, levels and a new player

## Experience

- **How much:** the enemy's challenge value, a fifth more for each other player, and more with the hero's
  `XPBoost`. The rule ran on EA's servers only. Footage
  gives the challenge value once: 1,366 for 1-1 (all its enemies together have about 1,361) and 480 to 500 for a boss, which
  has 500. Darkspin gives twice that. The share for other players is Darkspin's. The scripts' `MarkNotWorthXP` is kept.
- **Levels:** property 0xC0B32F0F of `ServerData`'s 0x3B01D7F6 has the most experience of each level from 1 to 99.
  `PlayerLevels` counts as the client does (0x9cea00). Above the last number the client falls back to level 1, so an
  account never gets more than that.
- **On the screen:** the client wants the total and works the bar out itself (0x9c3350). A new level plays
  `level_up_effect` on the hero.
- **To keep:** it goes into the account when the planet is won, as in Darkspin. DNA counts at once.
- **Heroes:** each level after the third lets the player choose one more hero (Darkspin's).

## A new player

`NewPlayer` gives an account what Darkspin's players have after the tutorial, which it took from recordings: 335
experience (level 3), 100 DNA, Blitz and Sage, one hero to choose, the Electro Claws, three open
crystal places and a bag for 180 items. Everything else is bought on the ship. `TEST_EVERYTHING_UNLOCKED` in the server config gives new accounts everything instead.

## What the first levels open

The game's own scripts (`Tutorial_*Unlock.lua` in folder 0x24F78AA1), named by `luaCallbackOnEnter` of a trigger. The
client runs the other half by itself: HELIX and the message.

| Level | Script | Opens |
|---|---|---|
| 1-1, half way | `RandomUnlock` | the hero's last ability (key 2) |
| 1-1, captain | `SoloSupportUnlock` | the hero's own squad ability |
| 1-2 | `SupportUnlock` | all squad abilities |
| 1-3, captain | `CatalystUnlock` | the crystal grid, and drops a crystal for each player |
| 2-1, captain | `OverdriveUnlock` | Overdrive, with a full bar |

- `FeatureLocks` holds what is open. A level already won has opened its part, so only `chain_progression` is saved.
- A boss's trigger that names a script leaves its horde to it (`nGameDirector.ActivateHordeSpawn`), after the message.
- The development command `unlock` opens everything in the running level.

## Not done

- The tutorial itself.
