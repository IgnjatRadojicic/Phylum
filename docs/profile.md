# The profile page

"View Profile" in the menu of the player's portrait opens a page of the game's own: `playerprofile.html` in
`Data/Web.package`, inside `helix.html`. It asks the server for `api.account.getAccount` with `include_feed`,
`include_decks`, `include_creatures` and `include_stats`; a friend's profile adds `id` or `name`.

- **All or nothing:** the page's script stops at the first value it does not find or finds empty, and then only shows
  its loading sign. `ProfilePage` and `PlayerStats::WriteProfile` write every value it reads, and the tests hold the list.
- **Apart from the sign-in:** the game itself asks for the same account at the login, without `include_stats`, and
  reads it with its own code. That answer is as it was.
- **Heroes:** `name_locale_id` is `<table>!<text>`, and a hero's table is the hash of its name without the variant
  ("Blitz").
- **No line breaks:** the game hands an answer to its page in one line of script, so every answer for a page is written
  without them (`API::set_page_body`). With them the page gets nothing.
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

## The Stats tab

`leaderboards.html` asks `api.leaderboard.getLeaderboard` with `name` (the column to sort by), `start`, `count`, `varient`
(`friends`, `centered`) and `vs`. `Leaderboard` answers with the column names, a `count`, and each player's values in elements
named like the columns. `progression` is the number of levels done in the upper 16 bits and the stars in the lower. Everyone
signed in to the server is on it, friends or not.

## One hero

A click on a hero opens `creatureprofile.html`, which asks for `api.creature.getCreature` with `include_abilities` and
`include_parts`. `DescribeHeroPage` puts the answer together, `ProfilePage::WriteDetails` writes it.

- **Abilities:** the page wants the table and number of each ability's name. Only the abilities' scripts say them, and
  those run in a level. `AbilityScripts` runs them once in a Lua state of its own, where all else they ask for leads nowhere.
  One that names no table has its text in the shared one, 0x46a91a19. All 500 names of the 100 heroes were checked
  against the game's own texts.
- **Items:** `png_key` is the loot table's `rigblockPngKey`; the pictures are in the game itself.
- **Values:** for the player's own heroes the page takes them from the game (`creator_id` is the player's own number).

A hero still to be activated has the same page, asked for with `api.creature.getTemplate`. For the player's own heroes the
game works the numbers out itself; here they must be in the answer, or the page stays empty. `HeroNumbers` makes them the
same way:

- **Which:** the game takes the names between `~` in a description and asks the script's `TranslateToken` for each
  (0x4ce8c0, 0x43a9d0). The server does not have the texts, so it asks for all 121 names the heroes' texts use, and sends those
  the script knows. `LifePlague.damage` is the number of another ability.
- **How they grow:** damage and healing by the main stat and the ability's coefficient (0x9e5b10, 0x9e5550), pets' damage too. A
  basic attack does no less than the weapon. The least is rounded, a half to the even number, the most rounded up.
- **Beside the name** stands what `primaryAttributeStat` says, damage if it says nothing (0x4cece0).

## When the page stays empty under Wine

On Linux about one start in three had pages that could not ask the server anything, whatever the server did:

- The pages call the game by names such as `callSporeNet`. EAWebKit keeps a name as text without an end mark, and copies
  it with `sprintf("%S")` (EAWebkit.dll + 0x132f68), which runs on into whatever lies behind it.
- If that cannot be converted, Wine's `msvcr90` gives up the whole copy. The name stays empty, and every call by it is
  dropped until the game is started again. In 6 of 6 starts watched, zeros behind the name went well and anything else failed.
- Microsoft's `msvcr90` writes letter by letter, so what it had copied should stay, and the engine then ends the name in
  the right place. This has not been watched on Windows.

Wine takes its own `msvcr90` even when told to use the game's, so the cure is in the game: a `sprintf` for the engine that
keeps what it has.

## Not done yet

- Entries for the Helix log.
