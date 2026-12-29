using System.Collections.Concurrent;
using System.Globalization;
using System.Xml.Linq;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Domain.Campaign;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Fleets;

/// <summary>
/// Whether what a fleet brings back can be true at all. Somebody who has broken into one could write a million DNA into a save, and the door sees
/// only the result. So only what nobody could ever win is refused: an honest player must never lose progress to this.
/// </summary>
internal sealed class SaveCheck(TimeProvider clock)
{
    /// <summary>The last levels give items of about 250.</summary>
    public const int HighestItemLevel = 400;

    /// <param name="Most">No save can have more, however long somebody plays.</param>
    /// <param name="AtOnce">So much more is never questioned. 0: only <paramref name="Most"/> counts.</param>
    /// <param name="PerMinute">So much of <paramref name="AtOnce"/> comes back each minute.</param>
    /// <param name="Given">So much a new account can have where the host gives everything away. 0: <paramref name="Most"/>.</param>
    /// <param name="Factor">How much more of it there is with the host's rules.</param>
    /// <param name="IsOnlyTold">More than <paramref name="AtOnce"/> can be right, but the host should know.</param>
    private sealed record Limit(string What, Func<XElement, long> Of, long Most, long AtOnce = 0, long PerMinute = 0, bool IsOnlyTold = false, long Given = 0, Func<IReadOnlyDictionary<string, string>, double>? Factor = null, bool HasGift = false);

    /// <summary>
    /// Early levels give about 200 DNA and 40 experience a minute, the last ones perhaps 5,000 DNA. Selling a whole bag at the end of the game
    /// brings about 115,000 at once. And somebody new who finishes a late level in a friend's party has finished all before it as well.
    /// </summary>
    private static readonly Limit[] Limits =
    [
        new("DNA", user => Account(user, "dna"), 1_000_000_000, 250_000, 20_000, Factor: DnaOf, HasGift: true),
        new("experience", user => Account(user, "xp"), 2_410_500, 100_000, 5_000, Factor: rules => FightsOf(rules) * AtLeastOne(rules, "Experience")),
        new("finished levels", user => Account(user, "chain_progression"), CampaignProgress.LevelCount, 5, 1, IsOnlyTold: true),
        new("items", user => Items(user).Count(), 5_000, 500, 50, Factor: ItemsOf),
        new("level", user => Account(user, "level"), 100),
        new("item level", user => Items(user).Select(item => Number(item.Element("level"))).DefaultIfEmpty().Max(), HighestItemLevel),
        new("heroes", user => user.Elements("creatures").Elements("creature").Count(), 150),
        new("heroes to choose", user => Account(user, "creature_rewards"), 200),
        new("room for items", user => Account(user, "unlock_inventory"), 600, Given: 2_500),
        new("places for catalysts", user => Account(user, "unlock_catalysts"), 9),
        new("planets in a row", user => Account(user, "unlock_fuel_tanks"), 5),
        new("squads", user => Account(user, "unlock_pve_decks"), 3),
    ];

    /// <summary>How much more there is to defeat, and to win from it. Rather too much: an honest player must never run into a limit.</summary>
    private static double FightsOf(IReadOnlyDictionary<string, string> rules)
    {
        const double fewestWaves = 3, elitesWorth = 6;  // An ordinary enemy is worth 6, and an elite 30 more
        var isRich = GameRules.NumberOf(rules, "Elites") > 1 || GameRules.NumberOf(rules, "EliteFirstLevel") > 0;
        return AtLeastOne(rules, "GroupSize") * AtLeastOne(rules, "Wanderers") * AtLeastOne(rules, "HordeStrength") * (1 + Math.Max(0, GameRules.NumberOf(rules, "HordeWaves")) / fewestWaves) * (isRich ? elitesWorth : 1);
    }

    private static double ItemsOf(IReadOnlyDictionary<string, string> rules) => FightsOf(rules) * AtLeastOne(rules, "ItemChance");

    /// <summary>What drops, what a match pays, and what more and better items sell for.</summary>
    private static double DnaOf(IReadOnlyDictionary<string, string> rules) =>
        FightsOf(rules) * Math.Max(AtLeastOne(rules, "Dna"), AtLeastOne(rules, "PvpDna")) + ItemsOf(rules) * AtLeastOne(rules, "ItemRarity") * AtLeastOne(rules, "RunRewards") - 1;

    private static double AtLeastOne(IReadOnlyDictionary<string, string> rules, string name) => Math.Max(1, GameRules.NumberOf(rules, name));

    /// <summary>What each player may still win at once, as a share of the limit, and since when. A share, as the limits of two fleets can differ. Forgotten when the door ends, and then they have all of it again.</summary>
    private readonly ConcurrentDictionary<SaveKey, (double[] Left, DateTimeOffset At)> _left = [];

    /// <param name="before">What the door has. Null for a player's first save.</param>
    /// <returns>What cannot be, in words for the host, or null. And what is only odd: more than half of what is allowed at once.
    /// <see cref="Verdict.Take"/> once the save is stored: one that has to be stored again must not count twice.</returns>
    /// <param name="rules">What the host has changed in the fleet that brings it.</param>
    public Verdict Look(SaveKey save, XElement now, XElement? before, IReadOnlyDictionary<string, string>? rules = null)
    {
        rules ??= new Dictionary<string, string>();
        var isAllGiven = before is null && GameRules.IsOn(rules, "EverythingUnlocked");
        var gift = before is null ? (long)GameRules.NumberOf(rules, "StartDna") : 0;
        var time = clock.GetUtcNow();
        var (had, since) = _left.TryGetValue(save, out var last) ? last : ([.. Limits.Select(_ => 1.0)], time);
        var minutes = Math.Max(0, (time - since).TotalMinutes);
        var left = new double[Limits.Length];
        string? odd = null;
        for (var i = 0; i < Limits.Length; ++i)
        {
            var limit = Limits[i];
            var (old, value) = (before is null ? 0 : limit.Of(before), limit.Of(now));
            if (value > (isAllGiven && limit.Given > 0 ? limit.Given : limit.Most) && value > old)  // What was already there is not this fleet's doing
            {
                return new Verdict(Tell(limit, old, value), null, Nothing);
            }
            if (limit.AtOnce == 0)
            {
                continue;
            }
            if (isAllGiven)
            {
                left[i] = 1;
                continue;
            }
            // Whoever wins five times as much may bring five times as much
            var factor = limit.Factor?.Invoke(rules) ?? 1;
            var (most, won) = (limit.AtOnce * factor, value - old - (limit.HasGift ? gift : 0));
            // What is spent counts back: somebody may sell a bag, buy it back, and sell it again
            var rest = Math.Min(most, had[i] * most + Math.Min(most, minutes * limit.PerMinute * factor) - won);
            if (rest < 0 && !limit.IsOnlyTold)
            {
                return new Verdict(Tell(limit, old, value), null, Nothing);
            }
            if (value > old && rest < most / 2)
            {
                odd ??= Tell(limit, old, value);
            }
            left[i] = Math.Max(0, rest) / most;
        }
        return new Verdict(null, odd, () => _left[save] = (left, time));

        static void Nothing()
        {
        }
    }

    /// <param name="Take">Counts what was won.</param>
    internal sealed record Verdict(string? Absurd, string? Odd, Action Take);

    private static string Tell(Limit limit, long old, long value) => string.Create(CultureInfo.InvariantCulture, $"{limit.What} from {old} to {value}");

    private static IEnumerable<XElement> Items(XElement user) => user.Elements("parts").Elements();

    private static long Account(XElement user, string name) => Number(user.Element("account")?.Element(name));

    /// <summary>As the game server reads it: 32 bits without a sign, so -1 is the largest there is. What is no number counts as more than anything.</summary>
    private static long Number(XElement? element) => element is null || element.Value.Length == 0 ? 0
        : long.TryParse(element.Value, NumberStyles.AllowLeadingSign, CultureInfo.InvariantCulture, out var number) ? number < 0 ? uint.MaxValue : Math.Min(number, uint.MaxValue)
        : uint.MaxValue;
}
