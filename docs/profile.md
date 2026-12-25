# The profile page

"View Profile" in the menu of the player's portrait opens a page of the game's own: `playerprofile.html` in
`Data/Web.package`, inside `helix.html`. It asks the server for `api.account.getAccount` with `include_feed`,
`include_decks`, `include_creatures` and `include_stats`; a friend's profile adds `id` or `name`.

- **All or nothing:** the page's script stops at the first value it does not find or finds empty, and then only shows
  its loading sign. `ProfilePage` and `PlayerStats::WriteProfile` write every value it reads, and the tests hold the list.
- **Apart from the sign-in:** the game itself asks for the same account at the login, without `include_stats`, and
  reads it with its own code. That answer is as it was.
- **Heroes:** `name_locale_id` is `<table>!<text>`, and a hero's table is the hash of its name without the variant
  ("Blitz"). The page counts the heroes by the nodes between the tags, so this answer has no line breaks in it.
- **The squad** is the one last played, `default_deck_pve_id`.
- **Pictures:** an edited hero has its own, any other the one of its kind (`scripts/hero_pictures.py`). The player's
  portrait is `avatar<avatar_id>` in `UI.package`, taken out by `scripts/player_pictures.py` or by the launcher.

## Statistics

`MissionStats` counts them in a level, and `Instance::KeepPlayerStats` adds them to the player every 5 seconds, when the
level is won and when it is lost. They are in the save under `<stats>`.

- The page's own list decides what there is: play time, kills (minions, lieutenants, bosses), deaths, damage and healing.
- Captains count as bosses, and what a pet does counts for its player. "Max" is the biggest single hit or heal.
- The PvP half is there and stays at 0 until there are PvP matches.
- How the original wrote the play time is not known; ours is `3h 04m 05s`.

## Not done yet

- A hero's own page (`creatureprofile.html`, `api.creature.getCreature`) stays empty: it needs the abilities' texts and
  the items with their pictures.
- "Stats" (`leaderboards.html`, `api.leaderboard.getLeaderboard`), and entries for the Helix log.
