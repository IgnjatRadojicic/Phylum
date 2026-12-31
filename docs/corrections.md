# Corrections to EA's scripts

Numbers that are no mistake, but that we chose differently, are in [balance.md](balance.md).

The server plays the scripts of 5.3.0.103 as they are, with their quirks. These are the exceptions, by the project owner's
choice: mistakes that EA put right itself soon after, or where its own text says something else. The script files are not
changed. `ScriptCorrections` lays the corrections over them once they are loaded, and `--check-scripts modifiers` tries
each one with the real scripts.

| What | In the script | Now | Why |
| --- | --- | --- | --- |
| Fiery Eruption (Char) | One enemy gets the first, strong hit | All who stand there at that moment, and nobody who comes later | Its text, hotfix of 17 June 2011 |
| Chrono Flux (Orion) | Cooldowns shrink to 33% | They shrink by 33% | Its text, hotfix of 17 June 2011 |
| Brutal Assault (Savage) | Marked as energy damage | Physical | Notes of 5.3.0.109 |
| Proximity Mine | Not marked as area damage | Marked | Notes of 5.3.0.109 |
| Gravity Storm (Andromeda) | Lifts everybody | Outside the arena not those immune to knockback and pull | Hotfix of 17 June 2011 |
| Soul Link | A second one is refused | It takes the place of the first | Notes of 5.3.0.109 |
| Quantum Strike (Maldri) | The weak blow lowers only the most damage | The least as well | The highest and the lowest go together in the other two blows |
| Poison Nova's item (Viper) | The nova is ready again after 10% of the time with 10% less cooldown | After 90% | The same mistake as in Chrono Flux |
| Krel's passive | Picking things up, obelisks and dancing count as abilities | They do not | Its text counts abilities |
| Ghostform's speed (Wraith) | Its light goes out as soon as it is lit | It stays while the speed lasts | |
| Shocks of Zrin, Stalkers and webbed lightning, Psistorm's silence, the rocket's slowing | Do not say what kind of control they are | They do | [Controls wear off](modifiers.md) by kind |
| Pipe Bomb (Seraph-XS), the Citadel's discharge | Not marked as energy damage | Marked | As Proximity Mine |
| Orcus calls his minions to eat them | He waits without end for one that cannot come | 25 seconds at most | |
| Health obelisk | Holds the hero until the orbs have fallen | Lets go after 0.4 s, his part of it | |
| Cages | The last hero standing can be caged when the others are dead | Not any more | A dead hero counts as locked away |
| Elites that rise again | Rise where something keeps the dead from rising | Stay down | |
| Eaters of the dead | Also go for corpses that nothing can target | Leave them | |
| Gravity Storm (Andromeda), interrupted | Its whirl stays | It ends | |
| Spores of two Torks | The second one's do nothing to whom the first one poisoned | Each gives his own poison | |
| Security teleporter that enemies block | Its old light stays on under the red one | It goes out | |
| Laser zones of the Citadel's guard | Hurt as much as it does at each new zone | As much as when it came | |
| Switches of the Infinity's puzzles | Do nothing while an enemy near them hunts somebody | Always work | |
| Nocturna's stealthy enemies | Their passive only shows them again | It hides them first | |

**What EA's server did beside the scripts:** the pick-ups of goal crystals, catalysts and resurrection capsules name an animation
(`pickup_quest_crystal`, `pickup_catalyst`, `pickup`) and hold the hero for a second, but do not play it. The other eight interactions
play theirs. The film of 1-1 (8:14) shows the hero reaching down for the goal crystal, so the server plays it for these three.
For the other two we have no clear picture; Darkspin plays it for the catalyst as well.

The hotfix of 17 June 2011 is known from a collection of old notes only; its own page was not found again.

**Left as it is:** Expunge (Viper) is marked as physical and as energy damage, so bonuses of both kinds count. Nothing of EA's
calls that a mistake.

**Left as it is:** Sleeping Cloud (Tork) reads `table.idModifiers` instead of its own data when an enemy leaves the cloud, and stops with
"attempt to index field 'idModifiers' (a nil value)" in the log. The enemy sleeps on until the ability ends or the sleep wears off, as in
the original.

**Resonance (Magnos) is no mistake of the script.** It raises `DefenseBoostPhysicalDamage`, which only EA's server read. Here
`AttackerDamage` adds, to every physical attack, the chance to dodge plus the chance to resist times that attribute, as the
ability's text says.

The client has the scripts too and works out its texts with them. So the description of Chrono Flux goes on saying 33%, and
the damage that the text of Brutal Assault shows can differ a little from what it does.
