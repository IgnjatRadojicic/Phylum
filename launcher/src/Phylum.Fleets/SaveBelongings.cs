using System.Globalization;
using System.Xml.Linq;

namespace Phylum.Fleets;

/// <summary>What a player owns, out of their save.</summary>
/// <param name="Heroes">By their names, such as "Blitz Alpha".</param>
/// <param name="Picks">How many heroes they may still choose.</param>
/// <param name="Room">How many items the bag holds.</param>
internal sealed record SaveBelongings(IReadOnlyList<OwnedHero> Heroes, int Picks, int Room, IReadOnlyList<OwnedItem> Items)
{
    /// <summary>The save comes from a fleet, and that could write anything into it.</summary>
    public const int LongestName = 40;

    private const string NotSold = "0";

    public static SaveBelongings Of(XElement user)
    {
        var account = user.Element("account");
        var inSquads = user.Elements("squads").Elements("squad").Elements("creatures").Elements("creature").Select(hero => hero.Attribute("id")?.Value).ToHashSet();
        var heroes = user.Elements("creatures").Elements("creature").Select(hero => (Id: Whole(hero, "id"), Name: NameOf(hero), IsInSquad: inSquads.Contains(hero.Element("id")?.Value))).ToList();
        var names = heroes.GroupBy(hero => hero.Id).ToDictionary(same => same.Key, same => same.First().Name);
        return new SaveBelongings([.. heroes.Select(hero => new OwnedHero(hero.Name, hero.IsInSquad))], Whole(account, "creature_rewards"), Whole(account, "unlock_inventory"),
            [.. user.Elements("parts").Elements("part").Where(item => (item.Element("market_status")?.Value ?? NotSold) == NotSold)
                .Select(item => new OwnedItem(Whole(item, "id"), Whole(item, "rigblock_asset_id"), Whole(item, "suffix_asset_id"), Whole(item, "level"), Whole(item, "rarity"), names.GetValueOrDefault(Whole(item, "creature_id"))))]);
    }

    /// <summary>The hero that goes first in the player's squad, for their picture. Null without one.</summary>
    public static string? FirstHero(XElement user)
    {
        var squad = user.Element("account")?.Element("default_deck_pve_id")?.Value;
        var squads = user.Elements("squads").Elements("squad").OrderBy(one => one.Element("id")?.Value == squad ? 0 : 1);
        var ids = squads.Elements("creatures").Elements("creature").Select(hero => hero.Attribute("id")?.Value).Where(id => id is not null and not "0").ToList();
        var heroes = user.Elements("creatures").Elements("creature").ToList();
        return ids.Select(id => heroes.Find(hero => hero.Element("id")?.Value == id)).OfType<XElement>().Concat(heroes).Select(NameOf).FirstOrDefault(name => name.Length > 0);
    }

    private static string NameOf(XElement hero) => hero.Attribute("template")?.Value is { Length: <= LongestName } name ? name : "";

    private static int Whole(XElement? parent, string name) => int.TryParse(parent?.Element(name)?.Value, NumberStyles.None, CultureInfo.InvariantCulture, out var number) ? number : 0;
}

internal sealed record OwnedHero(string Name, bool IsInSquad);

/// <param name="Number">Which of the player's items it is.</param>
/// <param name="Part">What it is: the number of its body part.</param>
/// <param name="Suffix">Its first name, which says what a unique item does.</param>
/// <param name="WornBy">Null: it lies in the bag.</param>
internal sealed record OwnedItem(int Number, int Part, int Suffix, int Level, int Rarity, string? WornBy);
