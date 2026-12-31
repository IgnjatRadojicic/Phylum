# What enemies and chests give

The client still has the server's own routine for this (`Darkspore.exe` 0x9ce140), so the rules here are the game's.
The numbers are from EA's tuning file (0x3B01D7F6 in `ServerData.package`), `LootPreferences` and `CrystalTuning`.
`EnemyDrops` waits for the moment after a death that the enemy's data names. `DropOdds` has the chances, `RewardDrops`
puts the things into the world and hands them out. Orbs are in [director.md](director.md).

What a thing is worth is its challenge value; an elite counts 30 more. An enemy's `dropType` says which kinds it can
give, and one that names none can give all. Copies and the resurrected give nothing (`MarkCantDropLoot`).
An enemy's summons do: the data of a boss's minions, turrets and Gravity Wells says orbs, and only the Shadow Boss marks
its copies as giving neither loot nor experience. A hero's own summons give nothing.

| | Tries | Chance of each | From |
|---|---|---|---|
| Crystal | One a player; a boss has two half of the time | 0.15 % for each point of worth, in whole percents | 1-4 |
| Item | One; a boss 3 to 5 a player; a captain or chest one a player | 0.45 % a point and player | The tutorial |
| DNA | One | 25 % | 1-1 |

The finder's `CrystalFind`, `LootFind` and `DNADropped` raise these; the finder is whoever dealt the last hit.

## Items

- **Rarity:** `npcDropRarityChances` by world. The first world has basic and uncommon ones only.
- **Level:** ten for each world and one for the planet, five less for a basic item, five more for a rare and ten more
  for an epic one, and six more from a boss (0x9cadd0). Rewards at the end of a run follow the same rule, with a bonus
  for planets in a row.
- **Which:** first the type of part, each as likely (feet from 3-1, hands from 5-1), then the science, then any
  part that fits the level, then its suffix and prefixes. A basic item needs a suffix marked basic. When no piece fits
  there is no item, as in the client.
- **Unique weapons:** each hero has two, for item level 131 and more (Skar 141, Orion 151). The game's data
  lets only the first drop and keeps the second back with level 999. Here it is the other way round (`HiddenWeapons`), by the
  project owner's choice. The two differ only in name and look, and whoever has a first one keeps it.
- **The tutorial:** its obelisks and enemies drop items of level 5, with the types of 1-1 and of any science.
  Approximate: the client's sum gives 4 there at most for a plain item, and no part starts below 5. The game's own
  words ask for them: "Obelisks contain items that can be equipped in the Editor".
- **Taking one:** a click runs the game's own `PickUpLoot` ability. The item is in the account at once.

## DNA

Worth × 0.1 × 4 × growth × a roll from 0.5 to 1.5. The growth is 3 % for each step of the difficulty up to 70, then 2 %
up to 130, then 1 %. It is taken by touch.

## Crystals

They drop from 1-4 on. The one in footage of 1-3 is a gift of the level's script, and as good as one of 1-4: level 14.

`CrystalTuning` gives the weights: 100 for a common one, 20 rare, 4 epic. `PickUpCrystal` puts one into the first open
slot of the grid; with none open it stays on the ground, until its two minutes (`lifetime` in its data) are over.

- **Slots:** three are free and six are bought with DNA. They open in the order of the client's 0xa17a70, not row by row.
- **Effect:** each crystal is a modifier on the hero in the field, with the crystal's level as its rank. For each full
  line of one colour it is in, it gets half as much again (event `CrystalBonus`). Diagonals are bought separately.

## Not known

- With several players the client lets them roll for an item. Here it goes to whoever picked it up.
