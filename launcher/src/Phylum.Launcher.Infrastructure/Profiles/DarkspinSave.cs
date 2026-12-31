using System.Globalization;
using System.Security.Cryptography;
using System.Xml.Linq;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Domain.Campaign;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Infrastructure.Profiles;

/// <summary>
/// Makes a save of our server out of a profile of Darkspin. Both keep what the game asks for, so nearly all of it has the same meaning and the
/// same numbers: heroes by name, items by the number of their file in the game, the steps of the tutorial as the game counts them.
/// </summary>
internal static class DarkspinSave
{
    /// <summary>The step with which the tutorial is over (docs/progression.md).</summary>
    private const int TutorialDone = 3000;

    private const int SquadCount = 3, Places = 3, HighestLevel = 100, MostDna = 1_000_000_000, MostExperience = 2_410_500;

    /// <summary>Our server's HeroNumber: no two heroes on a computer may have the same, or the game mixes up their bodies. Darkspin counts from one.</summary>
    private const int LowestHero = 1_000_000;

    /// <summary>Ours, and theirs.</summary>
    private static readonly (string Name, string Column)[] Stats =
    [
        ("seconds", "play_time_second"), ("deaths", "death"), ("damageDealt", "damage_dealt"), ("damageTaken", "damage_taken"), ("damageMax", "damage_maximum"),
        ("healing", "healing"), ("healingReceived", "healing_received"), ("healingMax", "healing_maximum"),
    ];

    /// <returns>Null for one who has not finished the tutorial: there is nothing to bring along.</returns>
    public static DarkspinProfile? Convert(Row user, Row[] heroes, Row[] items, Row[] squads, Row[] places, Row? stats, string pictures)
    {
        if (user.Number("onboarding_progress") < TutorialDone || heroes.Length == 0)
        {
            return null;
        }
        var numbers = new Dictionary<long, int>();
        foreach (var hero in heroes)
        {
            numbers[hero.Number("id")] = NewNumber(numbers.Values);
        }
        var name = user.Text("display_name");
        var save = new XElement("user",
            new XElement("name", ""),
            new XElement("password", ""),
            Account(user),
            new XElement("creatures", heroes.Select(hero => Hero(hero, numbers))),
            new XElement("squads", Squads(squads, places, numbers)),
            Totals(stats),
            Items(user, items, numbers));
        return new DarkspinProfile(name, ServerSave.Picture(save), ServerSave.Contents(save), ServerSave.WithoutPassword(save), Looks(heroes, numbers, pictures));
    }

    private static int NewNumber(ICollection<int> taken)
    {
        int number;
        do
        {
            number = RandomNumberGenerator.GetInt32(LowestHero, int.MaxValue);
        }
        while (taken.Contains(number));
        return number;
    }

    private static XElement Account(Row user)
    {
        long Of(string column, long most, long least = 0) => Math.Clamp(user.Number(column), least, most);
        // Theirs counts the bags that were bought, ours the items that fit
        var room = Of("unlock_inventory_identify", 600, 180);
        return new XElement("account",
            new XElement("tutorial_completed", "Y"),
            new XElement("chain_progression", Of("chain_progression", CampaignProgress.LevelCount)),
            new XElement("creature_rewards", Of("creature_reward", 100)),
            new XElement("default_deck_pve_id", Of("default_deck_pve_id", SquadCount, 1)),
            new XElement("dna", Of("dna", MostDna)),
            new XElement("level", Of("level", HighestLevel, 1)),
            new XElement("xp", Of("xp", MostExperience)),
            new XElement("avatar_id", user.Number("avatar_id") is >= 0 and var picture && picture < ProfilePicture.All.Count ? picture : 0),
            new XElement("id", RandomNumberGenerator.GetInt32(1, int.MaxValue)),  // Any two saves may meet on one server
            new XElement("new_player_inventory", 1),
            new XElement("new_player_progress", Of("onboarding_progress", 9000)),
            new XElement("cashout_bonus_time", Of("cashout_bonus_time", 1)),
            new XElement("star_level", Of("star_level", 10)),
            new XElement("unlock_catalysts", Of("unlock_catalyst", 9, 3)),
            new XElement("unlock_diagonal_catalysts", Of("unlock_diagonal_catalyst", 1)),
            new XElement("unlock_fuel_tanks", Of("unlock_fuel_tank", 5, 2)),
            new XElement("unlock_inventory", room),
            new XElement("unlock_inventory_identify", room),
            new XElement("unlock_pve_decks", Of("unlock_pve_deck", SquadCount, 1)),
            new XElement("unlock_pvp_decks", Of("unlock_pvp_deck", 1)),
            new XElement("unlock_stats", Of("unlock_stat", 18)),
            new XElement("unlock_editor_flair_slots", Of("unlock_editor_flair_slot", 6, 3)),
            new XElement("grant_all_access", 1));
    }

    private static XElement Hero(Row hero, Dictionary<long, int> numbers) => new("creature",
        new XAttribute("template", hero.Text("template_name")),
        new XElement("id", numbers[hero.Number("id")]),
        new XElement("version", Math.Clamp(hero.Number("version"), 1, int.MaxValue)),
        new XElement("gear_score", hero.Amount("gear_score")),
        new XElement("item_points", hero.Amount("item_point")),
        new XElement("png_large_url", ""),
        new XElement("png_thumb_url", ""));

    private static IEnumerable<XElement> Squads(Row[] squads, Row[] places, Dictionary<long, int> numbers)
    {
        var heroes = new int[SquadCount, Places];
        foreach (var squad in squads.Where(squad => squad.Text("category") is "" or "pve" && squad.Number("slot") is >= 1 and <= SquadCount))
        {
            foreach (var place in places.Where(place => place.Number("squad_id") == squad.Number("id") && place.Number("position") is >= 0 and < Places))
            {
                heroes[squad.Number("slot") - 1, place.Number("position")] = numbers.GetValueOrDefault(place.Number("creature_id"));
            }
        }
        if (heroes.Cast<int>().All(hero => hero == 0))  // Nobody can play without one
        {
            var first = 0;
            foreach (var hero in numbers.Values.Take(Places))
            {
                heroes[0, first++] = hero;
            }
        }
        return Enumerable.Range(0, SquadCount).Select(squad => new XElement("squad",
            new XElement("id", squad + 1),
            new XElement("creatures", Enumerable.Range(0, Places).Select(place => new XElement("creature", new XAttribute("id", heroes[squad, place]))))));
    }

    /// <summary>
    /// Those that the player has. What the shop offers and what was sold is made anew there.
    /// They keep their numbers: a hero's picture names the worn items by player and item, and the game finds their bonuses by nothing else.
    /// </summary>
    private static XElement Items(Row user, Row[] items, Dictionary<long, int> numbers)
    {
        var taken = new HashSet<long>();
        var last = items.Select(item => item.Number("item_id")).Where(id => id is > 0 and < int.MaxValue).DefaultIfEmpty().Max();
        var mine = items.Where(item => item.Number("market_status") == 0 && item.Number("rigblock_asset_id") is (>= 1 and <= 1573) or (>= 10001 and <= 10835)).Select(item => new XElement("part",
            new XElement("id", Keep(item.Number("item_id"))),
            new XElement("is_flair", item.Number("is_flair") != 0 ? 1 : 0),
            new XElement("cost", Math.Clamp(item.Number("cost"), 0, MostDna)),
            new XElement("creature_id", numbers.GetValueOrDefault(item.Number("creature_id"))),
            new XElement("level", Math.Clamp(item.Number("level"), 0, 400)),
            new XElement("market_status", 0),
            new XElement("rarity", Math.Clamp(item.Number("rarity"), 0, 6)),
            new XElement("status", Math.Clamp(item.Number("status"), 0, 255)),
            new XElement("usage", Math.Clamp(item.Number("usage"), 0, 255)),
            new XElement("creation_date", Math.Max(item.Number("creation_date"), 0)),
            new XElement("rigblock_asset_id", item.Number("rigblock_asset_id")),
            new XElement("prefix_asset_id", item.Number("prefix_asset_id")),
            new XElement("prefix_secondary_asset_id", item.Number("prefix_secondary_asset_id")),
            new XElement("suffix_asset_id", item.Number("suffix_asset_id")))).ToList();
        return new XElement("parts", new XAttribute("last_id", last), new XAttribute("origin", (uint)user.Number("id")), mine);

        long Keep(long id)
        {
            var kept = id is > 0 and < int.MaxValue && taken.Add(id) ? id : ++last;
            taken.Add(kept);
            return kept;
        }
    }

    private static XElement? Totals(Row? stats) => stats is null ? null : new XElement("stats",
        ((string[])["pve", "pvp"]).SelectMany(mode => Stats.Select(stat => new XElement($"{mode}_{stat.Name}", stats.Amount($"{mode}_{stat.Column}").ToString(CultureInfo.InvariantCulture)))),
        new XElement("pve_minionKills", stats.Number("pve_minion_kill")),
        new XElement("pve_specialKills", stats.Number("pve_special_kill")),
        new XElement("pve_bossKills", stats.Number("pve_boss_kill")),
        new XElement("pvp_wins", stats.Number("pvp_win")),
        new XElement("pvp_losses", stats.Number("pvp_loss")),
        new XElement("pvp_playerKills", stats.Number("pvp_player_kill")));

    /// <summary>The game made these pictures itself, and gave them to Darkspin as it does to us.</summary>
    private static List<HeroLook> Looks(Row[] heroes, Dictionary<long, int> numbers, string pictures)
    {
        var looks = new List<HeroLook>();
        foreach (var hero in heroes)
        {
            if (Read(hero, "large") is { } large && Read(hero, "thumb") is { } thumb && HeroLook.TryCreate((uint)numbers[hero.Number("id")], large, thumb, out var look))
            {
                looks.Add(look);
            }
        }
        return looks;

        byte[]? Read(Row hero, string size)
        {
            var file = new FileInfo(Path.Combine(pictures, FormattableString.Invariant($"{hero.Number("id")}_{hero.Number("version")}_{size}.png")));
            return file.Exists && file.Length <= HeroLook.MaxBytes ? File.ReadAllBytes(file.FullName) : null;
        }
    }
}
