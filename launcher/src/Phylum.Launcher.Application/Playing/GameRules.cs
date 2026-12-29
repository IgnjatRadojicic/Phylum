using System.Diagnostics.CodeAnalysis;
using System.Globalization;
using System.Text;

namespace Phylum.Launcher.Application.Playing;

public enum GameRuleKind
{
    /// <summary>Such as 1.5.</summary>
    Number,
    Whole,
    Switch,
    Text,
}

/// <param name="Usual">As EA had it, or as we have found it.</param>
/// <param name="Most">Of a text, its length in bytes: so the game server counts.</param>
public sealed record GameRule(string Name, GameRuleKind Kind, string Usual, double Least = 0, double Most = 0);

/// <summary>
/// What a host may change about the game: names with values, and only those that are not as usual. The game server knows the same names and limits
/// (gamerules.h). A new rule is a line here, one there, and what the server does with it. The panel is built with this same file.
/// </summary>
public static class GameRules
{
    public static IReadOnlyList<GameRule> All { get; } =
    [
        Factor("Experience", 0, 100), Factor("Dna", 0, 100), Factor("ItemChance", 0, 20), Factor("CrystalChance", 0, 20), Factor("ItemRarity", 0, 10), Factor("RunRewards", 0, 10), Switch("DailyBonus", true),
        Factor("EnemyHealth", 0.1, 100), Factor("EnemyDamage", 0, 100), Factor("GroupSize", 0.25, 3), Factor("Wanderers", 0, 4), Factor("PartyStrength", 0, 3),
        Factor("Elites", 0, 50), Whole("EliteFirstLevel", 0, 0, 72), Whole("EliteTraits", 0, 0, 3),
        Whole("HordeWaves", 0, -3, 10), Factor("HordeStrength", 0.25, 3), Number("HordePause", 1.8, 0, 60),
        Factor("Orbs", 0, 10), Factor("OrbHealing", 0, 10), Whole("Revivals", 3, 0, 50), Number("RevivalDelay", 30, 0, 600), Whole("RevivalKills", 20, 0, 200),
        Switch("Pvp", true), Switch("PvpBots", true), Factor("PvpDna", 0, 100), Number("PvpCountdown", 9.17, 6, 60), Number("PvpRest", 5, 1, 60),
        Switch("SkipTutorial", false), Whole("StartDna", 0, 0, 1_000_000), Switch("EverythingUnlocked", false),
        new("Welcome", GameRuleKind.Text, "", Most: 200),
    ];

    private static readonly Dictionary<string, GameRule> ByName = All.ToDictionary(rule => rule.Name, StringComparer.OrdinalIgnoreCase);

    public static GameRule? Find(string name) => ByName.GetValueOrDefault(name);

    private const string On = "true", Off = "false";

    /// <returns>What is wrong, in words for the one who wrote it.</returns>
    public static IEnumerable<string> Problems(IEnumerable<KeyValuePair<string, string>> chosen, string where)
    {
        foreach (var (name, value) in chosen)
        {
            if (!ByName.TryGetValue(name, out var rule))
            {
                yield return $"{where}: there is no rule {name}.";
            }
            else if (!TryClean(rule, value, out _))
            {
                yield return rule.Kind switch
                {
                    GameRuleKind.Switch => $"{where}: {rule.Name} is true or false.",
                    GameRuleKind.Text => $"{where}: {rule.Name} is one line of {rule.Most} letters at most. Letters that are not English count twice or more.",
                    _ => string.Create(CultureInfo.InvariantCulture, $"{where}: {rule.Name} goes from {rule.Least} to {rule.Most}{(rule.Kind == GameRuleKind.Whole ? ", in whole numbers" : "")}."),
                };
            }
        }
    }

    /// <summary>Each written in the one way that the game server reads. What is wrong is left out: ask <see cref="Problems"/> before.</summary>
    /// <param name="keepUsual">For one fleet: it can want what is usual where the server does not.</param>
    public static SortedDictionary<string, string> Clean(IEnumerable<KeyValuePair<string, string>> chosen, bool keepUsual = false)
    {
        var clean = new SortedDictionary<string, string>(StringComparer.Ordinal);
        foreach (var (name, value) in chosen)
        {
            if (!ByName.TryGetValue(name, out var rule) || !TryClean(rule, value, out var text))
            {
                continue;
            }
            if (keepUsual || text != rule.Usual)
            {
                clean[rule.Name] = text;
            }
            else
            {
                clean.Remove(rule.Name);  // The later one counts
            }
        }
        return clean;
    }

    /// <summary>What counts in a fleet that has some of its own.</summary>
    public static SortedDictionary<string, string> Join(IReadOnlyDictionary<string, string> all, IReadOnlyDictionary<string, string> own) => Clean([.. all, .. own]);

    /// <summary>What a number is, chosen or usual.</summary>
    public static double NumberOf(IReadOnlyDictionary<string, string> clean, string name) => double.Parse(clean.GetValueOrDefault(name, ByName[name].Usual), CultureInfo.InvariantCulture);

    public static bool IsOn(IReadOnlyDictionary<string, string> clean, string name) => clean.GetValueOrDefault(name, ByName[name].Usual) == On;

    private static bool TryClean(GameRule rule, string value, [NotNullWhen(true)] out string? clean)
    {
        clean = rule.Kind switch
        {
            GameRuleKind.Switch => bool.TryParse(value, out var isOn) ? isOn ? On : Off : null,
            GameRuleKind.Text => value.Trim() is var text && Encoding.UTF8.GetByteCount(text) <= rule.Most && !text.Any(char.IsControl) ? text : null,
            // Never in the way of the computer's language: "1,5" would be 15, or 1
            _ => double.TryParse(value, NumberStyles.AllowLeadingSign | NumberStyles.AllowDecimalPoint, CultureInfo.InvariantCulture, out var number) && number >= rule.Least && number <= rule.Most
                && (rule.Kind != GameRuleKind.Whole || number == Math.Floor(number)) ? number.ToString("0.####", CultureInfo.InvariantCulture) : null,
        };
        return clean is not null;
    }

    private static GameRule Factor(string name, double least, double most) => Number(name, 1, least, most);

    private static GameRule Number(string name, double usual, double least, double most) => new(name, GameRuleKind.Number, usual.ToString("0.####", CultureInfo.InvariantCulture), least, most);

    private static GameRule Whole(string name, int usual, int least, int most) => new(name, GameRuleKind.Whole, usual.ToString(CultureInfo.InvariantCulture), least, most);

    private static GameRule Switch(string name, bool usual) => new(name, GameRuleKind.Switch, usual ? On : Off);
}
