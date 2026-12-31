# New variants of abilities

A hero's ability can have two variants, each from a unique item. The game has them for ten heroes ([items.md](items.md)).
The other fifteen get theirs here, one hero at a time.

They are off. This turns them on in the server's `config.xml`:

```xml
<config key="ABILITY_ITEMS" value="true" />
```

**The player needs an add-on file for the game,** or such an item shows `***` for its name. The launcher does not make it yet.

## How it works

- **The item** is a suffix with a number the game does not use (`AbilityItems`). It always counts for who wears it,
  and drops only with the setting on. Off, its level is 999, as EA keeps its own items back.
- **The rank** comes from `ItemPower`: 5 for one variant, 7 for the other.
- **What a rank does** is in `ScriptVariants`, our own code laid over the game's script once it is loaded. The game's
  scripts are not changed. They have pairs of values, the second for the arena it seems, as stuns take half as long
  there. The server does not use the second yet.

## The items

Each has its hero's genesis and class, and is worn in the offense slot. The number is the item level it drops from.

| Hero, ability | Rank 5 | Rank 7 |
|---|---|---|
| Arborus, Arboreal Might | **Gunta's** (31): each stack gives 5% health and no damage | **Sukoba's** (41): 15% damage a stack, three stacks at most (10% and five without an item) |
| Jinx, Curse of Weakness | **Nashak's** (31): enemies take 50% more damage and deal as much as before | **Vakra's** (41): they deal half, and take no more than before |
| Maldri, Probability Assault | **Zelem's** (31): when it ends, enemies within 5 of him stand 5 to 15 away from him | **Nexun's** (41): a critical hit of his sets off three different effects, any other hit one |
| Orion, Chrono Flux | **Gantar's** (41): takes the target's buffs, and Orion gets each once at its highest rank | **Tachyon's** (41): friends within 10 of the target get Orion's haste |

- **Chrono Flux:** with either item cooldowns do not get shorter.
- **Probability Assault:** bosses are moved as well. `DealtDamage` and `TookDamage` say in GUID 8 whether the hit was critical. An
  effect after a banishing one does not land, as nothing touches the banished.
- `--check-scripts modifiers` tries each with the game's script (`...-items-...`, `probability-assault-...`).
