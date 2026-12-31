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

## Maldri: Probability Assault

| Item | Rank | What it does |
|---|---|---|
| Zelem's, from level 31 | 5 | When it ends, enemies within 5 of him stand 5 to 15 away from him |
| Nexun's, from level 41 | 7 | A critical hit of his sets off three different effects, any other hit one |

- Bosses are moved as well.
- `DealtDamage` and `TookDamage` say in GUID 8 whether the hit was critical.
- `--check-scripts modifiers` tries both with the game's script (`probability-assault-...`).
