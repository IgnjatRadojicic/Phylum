# Items: what they give, wearing them, and the shop

What drops, and with which odds, is in `docs/loot.md`.

## What an item gives

`ItemStats` works it out as the client does (0x9cd3d0); the game's own tooltip shows the same numbers. The values are
from `LootPreferences`.

- **Points.** An item has 50, times 1.05 for each of its first ten levels (1.04 up to level 70, then 1.035, 1.03 and
  1.02), and a fifth more for each stat its improvements raise.
- **Shares.** The suffix gets all of them on a basic or uncommon item, 60 % on a rare and 40 % on an epic one; the
  prefixes get the rest (40, or 30 and 30). A unique item counts as uncommon, a rare unique as rare, an epic unique as
  epic.
- **Prices.** Strength, dexterity and mind cost ten points each, power three, health and the ratings one. Other values
  are given as they are, percents as fractions.
- **The slot** gives something by itself: offense 22 critical rating, defense 75 health, utility 25 power (all of a
  hundred, bought with the points); hands 0.25 % faster shots for each level and feet as much speed.
- A hero without hands or feet gets what those would give from the weapon, from 5-1 and 3-1 on.
- **Weapons** scale the hero's damage with 0.58824 times the level's growth.

## What a unique item does besides

24 suffixes have one more thing, and the installer's parser leaves it out. `ItemPower` has them all.

- **20 raise a hero's squad ability** to rank 5 or 7 of 8 (`abilityImproved`), two for each of ten heroes. The rank is
  that of the hero who wears it, whoever is on the field. The server uses its own rank, not the one in the request.
- **More of them,** two a hero, are new and only drop with `ABILITY_ITEMS` in `config.xml` ([variants.md](variants.md)).
- **4 keep a modifier running** on the wearer (`modifierGranted`): `Loot_ManaShield`, `Loot_ShockField`,
  `Loot_AbilityDamageReduction` and `Loot_AbilityASBoost`. It starts and ends as the hero's passive does.

## What a hero has

`HeroGear` adds up the six items, `Object::PutOn` gives them to the hero (0x9e2800). A stat stops at the class's
limit, which the ship's stat upgrades raise (property 0xF11B9979). Speed never more than doubles. The hero's level is
the level whose growth is the mean of the items' (`ItemStats::GearScore`).

## Wearing them

The editor sends everything at once: `api.creature.updateCreature` with the items by number, the cost in DNA, the new
level, and two pictures.

- **The pictures are the hero.** As in Spore, the client builds the edited hero from the picture. `HeroPictures` keeps
  them by hero and version. Version 1 is the hero as EA made it and has no picture.
- **The picture names the items.** Each body part in it has the `reference_id` of its item, and the hero page in a level finds
  the bonuses by nothing else (0x4ce400). So items keep their numbers, also in an import. Darkspin's reference is its player's
  number times 2^32 plus the item's; the save keeps that player's number as `origin` (`Part::GetReference`). Items put on a hero
  without the editor count in fights but give the page nothing.
- **A missing picture** keeps the client at the login: it waits for it, or asks `resetCreature` again and again. A save
  from another computer comes without them. So the client is told version 1 for such a hero (`HeroLook`), while the save
  keeps its version and items, and the look is back once the picture is.
- **The pictures' addresses** are made for each answer. Those in the save may have another server's host and port.
- **In a level** the client keeps looks by a single number. An edited hero's holds its version and its id; an original
  one has its noun's (`HeroPictures::LookOf`, Darkspin's formula).
- **On the ship** the client has a list of which body belongs to which hero's number (0x661230). It lies on disk and serves
  every player of that computer. The sign-in corrects it for the heroes of the account, but a hero just activated does
  not replace an entry that is there (0x661a30): with numbers that counted from one, Wraith turned into another player's
  Blitz once he had been scrolled out of sight. So each new hero gets a number of its own (`HeroNumber`).
- The client counts an item's rarity and market status from one (0x4acc60), the messages inside a level from zero.

## The shop

One request holds everything, such as `p12;s7` (0x435820). `Vendor::Trade` does all of it or nothing.

| | | Rule |
|---|---|---|
| `p` | buy a weapon | from `WeaponTuning`: its price, the least player level and planet |
| `s` | sell | half the price of the item's level; not while worn |
| `b` | buy back | for the same DNA, until the next login |
| `f` | make decoration | free; it then gives nothing and takes no room |

The client can also buy a part with market status 1 with `b`, but nothing in 5.3.0.103 shows one: it has no tab for
such offers and never asks for them (`api.inventory.getPartOfferList` is not in it). Darkspin adds a tab to the client.
The "Store" of the ship's web pages only opened EA's website. So the 381 weapons, selling and buying back are the whole
shop, and there are no changing offers to bring back.

An item found while the bag is full is sold at once and waits under `b` (the game's text 0x0b874922).
That text says to recover it "before going to another planet", so EA's server may have forgotten sold items then. Here they
stay until the next login: nothing else says when, and this way nobody loses one by mistake.
The program holds no reference to that text, and it was not seen after a level that ended with a full bag. An overfull
bag gives "Inventory full - sell items to clear space" in the hero room, and its window stays open until there is room.

## Upgrades

`ShipUpgrades` has all 48 of `UnlocksTuning` (0x50 bytes each: number, the upgrade before it, price, level, rank, kind,
value). The installer's parser gets this file wrong. An upgrade needs its level, its price and the one before it. The
bag's value is the number of places, and the client takes it from `unlock_inventory`.

## Squads

`api.deck.updateDecks` comes when the player leaves the hero room, with all nine places of the three squads in one list
and 0 for an empty one. In the answers an empty place needs a node too, as the client fills them in order.

The client also knows squads of a kind `pvp`, but this version can not show them in the hero room and plays PvP with the
campaign's (0x4039A0). A hero in any squad can not be added to another one (0x414C10). So a player has three squads and none
for PvP: its heroes could never be put back, and the room can not be left with an incomplete squad.

## Pictures and accounts

A picture's name has the hero's id and version but no account, and two accounts can have the same ids. So a new version comes
from the picture: the first 30 bits of its SHA-256 (`HeroPictures::VersionOf`). The client only puts the number into the
name it asks for. One look has the same number on every computer, and a hero taken along needs no new one.
