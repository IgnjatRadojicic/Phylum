# Experience, levels and a new player

## Experience

- **How much:** twice the enemy's challenge value, a fifth more for each other player, and more with the hero's
  `XPBoost`. The rule ran on EA's servers only; these numbers are Darkspin's. The scripts' `MarkNotWorthXP` is kept.
- **Levels:** property 0xC0B32F0F of `ServerData`'s 0x3B01D7F6 has the most experience of each level from 1 to 99.
  `PlayerLevels` counts as the client does (0x9cea00). Above the last number the client falls back to level 1, so an
  account never gets more than that.
- **On the screen:** the client wants the total and works the bar out itself (0x9c3350). A new level plays
  `level_up_effect` on the hero.
- **To keep:** it goes into the account when the planet is won, as in Darkspin. DNA counts at once.
- **Heroes:** each level after the third lets the player choose one more hero (Darkspin's).

## A new player

`NewPlayer` gives an account what Darkspin's players have after the tutorial, which it took from recordings: 335
experience (level 3), 100 DNA, Blitz and Sage, one hero to choose, the Electro Claws, three open crystal places and a bag for 180 items. Everything else is bought on
the ship. `TEST_EVERYTHING_UNLOCKED` in the server config gives new accounts everything instead.

## Not done

- The tutorial itself.
