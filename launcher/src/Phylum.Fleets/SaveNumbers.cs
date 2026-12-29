using System.Globalization;
using System.Xml.Linq;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Launcher.Infrastructure.Profiles;

namespace Phylum.Fleets;

/// <summary>What one can say about a player in numbers, out of their save. The game server counts them (docs/profile.md), and nobody can win anything with them.</summary>
/// <param name="Seconds">In levels, not on the ship.</param>
internal sealed record SaveNumbers(int Level, long Experience, long Dna, int Heroes, int LevelsFinished, long Seconds, long Deaths, long Minions, long Lieutenants, long Bosses,
    long DamageDealt, long DamageTaken, long Healing, long PvpSeconds, long Wins, long Losses, long PlayerKills, long PvpDeaths, string? Hero)
{
    /// <summary>No honest number comes near it, and sums of these still fit into a number of the database.</summary>
    private const double Most = 1e15;

    public static SaveNumbers Of(XElement user)
    {
        var contents = ServerSave.Contents(user);
        var stats = user.Element("stats");
        return new SaveNumbers(contents.Level, Read(user.Element("account"), "xp"), contents.Dna, contents.Heroes, contents.Progress.LevelsDone,
            Read(stats, "pve_seconds"), Read(stats, "pve_deaths"), Read(stats, "pve_minionKills"), Read(stats, "pve_specialKills"), Read(stats, "pve_bossKills"),
            Read(stats, "pve_damageDealt"), Read(stats, "pve_damageTaken"), Read(stats, "pve_healing"),
            Read(stats, "pvp_seconds"), Read(stats, "pvp_wins"), Read(stats, "pvp_losses"), Read(stats, "pvp_playerKills"), Read(stats, "pvp_deaths"), SaveBelongings.FirstHero(user));
    }

    private static long Read(XElement? parent, string name) =>
        double.TryParse(parent?.Element(name)?.Value, NumberStyles.Float, CultureInfo.InvariantCulture, out var number) && number > 0 ? (long)Math.Min(number, Most) : 0;
}
