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
- **To keep:** it goes into the account when the planet is won, as in Darkspin. DNA counts at once, and is saved within two seconds.
- **Heroes:** each level after the third lets the player choose one more hero (Darkspin's).

## A new player

A new account has Blitz and Sage, one hero to choose, three open crystal places, a bag for 180 items, and the
tutorial before it (`NewPlayer`). Everything else is bought on the ship. `TEST_EVERYTHING_UNLOCKED` in the server
config gives new accounts everything instead, and no tutorial.

The client goes by the account's `new_player_progress`:

| Progress | What | Who sets it |
|---|---|---|
| 0 | The prologue on the ship | the server |
| 1000, 2000 | The tutorial | the client (0x52d2e2, 0x5174b9) |
| 3000 | The tutorial is over; the lessons on the ship begin | the server |
| 4000 to 9000 | The lessons, one room after the other | the client. It keeps 4000 and 5000 to itself (0x5187e0) |

3000 asks for a third hero, 4000 for it to be added to the squad, 5000 for the editor. One who leaves in between comes back
with 3000, where every way out of the room is locked and nothing is left to activate. So at the login the server takes the
step from what the player has (`ShipLessons`).

## The tutorial

Level 0, `Darkspore_Tutorial_cryos_1`. Unlike all others, its enemies and capsules stand where its designers put
them (`EnemySpawner::SpawnPlaced`, `OrbDrops::Place`).

- It begins with Blitz and the basic attack. Triggers in the level open the rest with the scripts below:
  `nTutorial_IntroAbilitySecond` two abilities, `nTutorial_IntroSecondCreatureUnlock` Sage. The field that locks
  heroes is number 22 of the player's record.
- The client asks for it with the game attribute `GameType` 1, not with a difficulty. There is no squad page: after
  status 4 it waits for GamePrepareForStart.
- Its squad is told when the party is complete (`MergeParty`), before the client loads. The client builds the looks of the
  squad while it loads (status 2 goes up by a third for each hero) and keeps them in `GraphicsCache.package`. For all other
  levels the ship has built them already. Told after the loading, a new player's hero stood in the level without a body
  until it was built: over 30 seconds on a slow computer, and never again after that.
- The arena behind the teleporter has no captain. Its last wave wins the level (`LevelEncounters::WinLevel`).
- "Return to ship" ends it without a results page: TutorialGameMsgs `0` with the account's experience makes the client
  fade out, and Blaze's NotifyGameStateChange to post-game makes it leave the game (Darkspin's finding).
- It is worth what Darkspin took from recordings: 335 experience (level 3), 100 DNA and the Electro Claws.

## A squad with an empty place

The client's hero bar draws all three places of the squad and crashes on one without a hero (0x41f950). An empty place
gets the looks of the squad's first hero (`Player::FillEmptyPlaces`), and field 22 of the player's record keeps it shut.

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
