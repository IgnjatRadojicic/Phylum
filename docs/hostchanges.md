# What a host gives and takes

The host of a server can give a player a hero, a hero pick or an item, and take a hero or an item from them. The game server alone
carries it out (`HostChanges`), also for a player who is not there. So there is one place that knows the rules.

The launcher's pipe has a line for it (`docs/signin.md`):

    change <account> <answer> <number> give-hero <noun> <text>
    change <account> <answer> <number> take-hero <noun> <text>
    change <account> <answer> <number> give-pick <text>
    change <account> <answer> <number> give-item <body part> <level> <rarity> <text>
    change <account> <answer> <number> give-named <suffix> <level> <rarity> <text>
    change <account> <answer> <number> take-item <item> <text>

- **give-named:** a unique item with this name ([variants.md](variants.md)), on any part that goes with it. The server does not look at the name's own level, as that is 999 while
  it is kept from dropping. `Giving` does, before it writes the change down.
- **number:** 32 lowercase hex characters, of this change alone. It is written into the save together with what it changed (`ChangeReceipts`). If the same
  one comes again it is answered with `done` and nothing happens. So whoever did not hear an answer can ask again.
- **answer:** `storage/released/<answer>` appears with one word in it. It does not appear if the save could not be written.
- **text:** what the player reads in the chat, at once or after the next sign-in.

| Answer | |
|---|---|
| `done` | It is in the save |
| `later` | A hero cannot be taken during a level, and somebody who has never played here has no save yet |
| `worn` | A hero wears the item |
| `last` | Nobody loses their only hero |
| `not-there`, `owned` | The player does not have it, or has it already |
| `full` | The bag is full, or they have 100 picks |
| `unknown` | No such hero, or no such item at that level and rarity |

## What the game shows

Seen in the game on 2026-12-29, with 5.3.0.103.

- **Items:** the game asks for its list when the editor opens and after a level, and forgets the old one. In a level a given item comes as loot
  (`SetLootPickup`).
- **Heroes and picks:** heroes only come with the sign-in, the number of picks also after a level. If the player activates a hero who was given to them meanwhile,
  `UnlockCreature` answers with the one they have, which costs no pick, and the game shows the hero. It took 0 for a hero as well.
- **A taken item is still there to see.** A hero cannot be saved with it: "Unable to Save Hero", and the old one stays. **The editor hangs for good if a sale or buying back is refused**
  (it waits for a yes, 0x4bdb80; not even Cancel works). So `Vendor::Trade` says yes to everything about an item that was taken since the sign-in, and does
  nothing. The game may show the price as earned until the next sign-in.
- **A taken hero is still there to see**, until the next sign-in. Editing them is refused with the same message. In their squad a hero who is in no squad takes the
  place, else it is empty, and `Player::FillEmptyPlaces` shuts it in the level.

## On a server with fleets

The door has a table `Changes` (`ChangeBook`), and each change is written down there before anything is sent. `SaveVault.CarryOutAsync` sends what waits to the player's fleet: right after the
order, before each sign-in, and every ten seconds while they play (`ChangeKeeper`).

- **Done** is only what the save on the door's own disk has the number of. What a fleet says is not enough: it may have crashed before it brought the save, the disk may be full, or somebody broke into it.
- As long as that is not so, the change waits and is sent again. The game server knows the number if it has done it already. So nothing is lost and nothing is done twice.
- A refusal ends it, apart from `later`.
- Before a sign-in it takes four seconds at most, because the player's launcher does not wait longer. The rest comes while they play.
- With PostgreSQL the accounts are not in the server's own backups. After going back to one, what was given since then counts as done but is not in the progress.
- For somebody who is away nothing is sent. It is done before their next sign-in, so that a hero is there at once.

Tried on 2026-12-29 with the real game and a fleet that was killed by force in the middle of six items: two were done, four waited, and after the next sign-in there were six.
