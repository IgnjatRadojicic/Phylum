# New variants of abilities

A hero's ability can have two variants, each from a unique item. The game has them for ten heroes ([items.md](items.md)).
The other fifteen get theirs here.

**The player's game needs an add-on file,** or such an item shows `***` for its name. The launcher makes it out of the player's own
game (`NewItemsFile`) and keeps it in its own folder. While the game runs, our helper shows it to the game as if it lay in `Data`
(`client_hook/hook.cpp`, at `ToOurs`), so nothing is written into the game's folder. The launcher says at each sign-in whether there is
a file. Only then the player finds these items (`NewItems`):

- **They come at the end of a run,** as every unique item does ([missionend.md](missionend.md)). Each player gets their own, so it does not
  matter what the others can see. Enemies and chests drop no unique items at all.
- An item that somebody has already goes on working, with the file or without. A game ends at an object that it does not know, so one
  without the file gets the usual one in its place (`NewItems::NounFor`).

**The looks:** the server asks for the effects by the names that EA gave them in a later version of the game. The add-on file has something
for each name. For who has a later Darkspore as well, that is EA's own effect out of it (`NewItemLooks`), and for everybody else the
most similar one that the game has. The list of both is `looks` in `items.json`.

A server that is started without the launcher can give them to everybody in its `config.xml`:

```xml
<config key="ABILITY_ITEMS" value="true" />
```

## How it works

- **The item** is a suffix with a number the game does not use (`AbilityItems`). It always counts for who wears it.
- **The rank** comes from `ItemPower`: 5 for one variant, 7 for the other.
- **What a rank does** is in `ScriptVariants`, our own code laid over the game's script once it is loaded. The game's
  scripts are not changed. They have pairs of values, the second for the arena it seems, as stuns take half as long
  there. The server does not use the second yet. `ScriptVariants` has a file for each genesis.
- **For friends without the file** the effects of these items are not there. Everything else is.

## The items

Names, levels, bonuses and what each does are the game's own. Each has its hero's genesis and class (Lumin's have no class)
and is worn in the offense slot. The number is the item level it drops from.

| Hero, ability | Rank 5 | Rank 7 |
|---|---|---|
| Arakna, Essence Volley | **Chagash's** (21): one shot that explodes 4 around it, 1 more for each soul | **Zejar's** (41): each shot takes the last buff of whom it hits, and Arakna gets it |
| Arborus, Arboreal Might | **Gunta's** (31): each stack gives 5% health and no damage | **Sukoba's** (41): 15% damage a stack, three stacks at most (10% and five without an item) |
| Char, Fiery Eruption | **Rygia's** (31): physical damage | **Tinder's** (41): one blast, and who stands in it burns for 4 a second, 4 seconds |
| Goliath, Arc Weld | **Voltari's** (21): leaps up to 12 instead of 7 | **Mjolnir's** (41): from the first enemy five arcs at once to others within 7 |
| Jinx, Curse of Weakness | **Nashak's** (31): enemies take 50% more damage and deal as much as before | **Vakra's** (41): they deal half, and take no more than before |
| Lumin, Chain Lightning | **Amalek's** (31): one enemy, 10 to 20 damage and a shock of 3 seconds, every 5 seconds | **Daneon's** (41): 5 to 15 damage, and 20% more energy damage taken for 3 seconds |
| Maldri, Probability Assault | **Zelem's** (31): when it ends, enemies within 5 of him stand 5 to 15 away from him | **Nexun's** (41): a critical hit of his sets off three different effects, any other hit one |
| Meditron, Reconstruct | **Surjon's** (21): at the end the friend loses all debuffs | **Ardale's** (31): the friend takes 25% less damage for 5 seconds |
| Orion, Chrono Flux | **Gantar's** (41): takes the target's buffs, and Orion gets each once at its highest rank | **Tachyon's** (41): friends within 10 of the target get Orion's haste |
| Savage, Savage Ally | **Oklob's** (31): the beast has 50% more health and 25% less strength, dexterity and mind | **Prinnia's** (41): the beast also hits a second enemy before it, within 6, for half the damage |
| Seraph-XS, Auto Turret | **Inoton's** (31): a beam that stays on its enemy, 3 to 5 damage each second | **Zaeto's** (41): homing missiles, 3 to 5 damage |
| Skar, Shadow Cloak | **Hajish's** (31): he loses his last debuff | **Skrae's** (41): enemies within 4 are frightened for a second |
| Tork, Sporogenesis | **Torkun's** (41): the cloud reaches 12 instead of 8 | **Dilke's** (51): heals 4 for each debuff instead of 3 |
| Vex, Chrono Blink | **Prenara's** (31): 12 to 18 damage, and enemies stand still for only a quarter of a second | **Ilumina's** (41): he blinks back at once |
| Zrin, Plasma Column | **Zerak's** (21): his pets get a column as well; all burn for 6 seconds and half as much | **Sikar's** (41): burns twice as often, half as much each time |

- **Arc Weld:** with few enemies near, some of Mjolnir's five arcs hit the same one. The game's script means to replace an arc that would
  come back to the first enemy, but loses it. Here it is replaced.
- **Chrono Flux:** with either item cooldowns do not get shorter.
- **Probability Assault:** bosses are moved as well. `DealtDamage` and `TookDamage` say in GUID 8 whether the hit was critical. An
  effect after a banishing one does not land, as nothing touches the banished.
- **Where they are not quite the original:** some modifiers that the client does not have are replaced by the most
  similar it has. Daneon's weakness is the scope's of the Citadel, Tinder's burn is Krel's, both with the item's numbers.
- **On purpose not the original:** Tork's two raise Sporogenesis, not Sleeping Cloud. Rygia's does physical damage, as
  its text says, and not energy damage.
- `--check-items CLASS` plays scenes with each item of a hero and without (`ItemMeasures`): enemies at many distances, blows in both
  directions, buffs and debuffs, deaths, repeated casts. Everything is in `script-items.txt`, to read the numbers off.
- `--check-scripts modifiers` tries each with the game's script (`VariantChecks`), and `--check-heroes` casts each at its
  ranks against real enemies.
