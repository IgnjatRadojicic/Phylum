using System.Globalization;
using Phylum.Fleets;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Server.Accounts;

namespace Phylum.Server;

/// <summary>The settings in <c>appsettings.json</c>, in the server's data folder.</summary>
internal sealed class ServerOptions
{
    /// <summary>What the server calls itself. Its key, not this, is what a launcher knows it by.</summary>
    public string Name { get; set; } = "Phylum Server";

    /// <summary>In one fleet. A crash hits no more than these, and there can be more fleets.</summary>
    private const int MostInAFleet = 16;

    /// <summary>In each fleet.</summary>
    public int Guests { get; set; } = 16;

    /// <summary>What players choose from. The rest are called "Fleet 1", "Fleet 2" and so on.</summary>
    public IList<string> FleetNames { get; init; } = [];

    /// <summary>The UDP port that players come in by. The firewall has to let it through.</summary>
    public int Port { get; set; } = 42200;

    /// <summary>The server's address or domain, for the codes. Without it, a public server is asked what the internet sees.</summary>
    public string? Address { get; set; }

    /// <summary>
    /// Who may come in. The whitelist is the usual one as long as the server does not check yet what a changed game sends it.
    /// </summary>
    public EntryKind Entry { get; set; } = EntryKind.Whitelist;

    public DatabaseKind Database { get; set; } = DatabaseKind.Sqlite;

    /// <summary>Only for PostgreSQL, such as <c>Host=localhost;Database=phylum;Username=phylum;Password=…</c>.</summary>
    public string? Connection { get; set; }

    /// <summary>Each edit of a hero stores two pictures. 0: no limit.</summary>
    public int HeroEditsPerHour { get; set; } = 30;

    /// <summary>For the pictures of all heroes that players have changed.</summary>
    public int PicturesMegabytes { get; set; } = 5000;

    /// <inheritdoc cref="ServerRules.AreJumpsWatched"/>
    public bool WatchJumps { get; set; } = true;

    /// <inheritdoc cref="ServerRules.HasLiveLog"/>
    public bool LiveLog { get; set; }

    public ChatRules Chat { get; set; } = new();

    /// <summary>What is not as usual in the game itself (<see cref="GameRules"/>).</summary>
    public IDictionary<string, string> Rules { get; init; } = new Dictionary<string, string>();

    /// <summary>The same for single fleets, by their number: "2" is the second one.</summary>
    public IDictionary<string, Dictionary<string, string>> FleetRules { get; init; } = new Dictionary<string, Dictionary<string, string>>();

    /// <summary>Players here do not know each other, so the game server does not take the game's word for everything.</summary>
    public FleetRules AllRules => new(new ServerRules { AreHeroCostsChecked = true, AreLevelsChecked = true, AreJumpsWatched = WatchJumps, HasLiveLog = LiveLog, HeroEditsPerHour = HeroEditsPerHour, Chat = Chat, Game = GameRules.Clean(Rules) },
        FleetRules.ToDictionary(fleet => int.Parse(fleet.Key, NumberStyles.None, CultureInfo.InvariantCulture) - 1, fleet => (IReadOnlyDictionary<string, string>)GameRules.Clean(fleet.Value, keepUsual: true)));

    public TimeSpan BackupEvery { get; set; } = TimeSpan.FromDays(1);

    public int BackupsKept { get; set; } = 14;

    /// <returns>What is wrong, in words for the one who wrote the file.</returns>
    public IEnumerable<string> Problems()
    {
        if (!ProfileName.TryCreate(Name, out _))
        {
            yield return $"Name: 1 to {ProfileName.MaxLength} letters, digits, spaces, '-' or '_'.";
        }
        if (Guests is < 1 or > MostInAFleet)
        {
            yield return $"Guests: 1 to {MostInAFleet} in each fleet. For more players, start more fleets.";
        }
        if (FleetNames.Any(name => !ProfileName.TryCreate(name, out _)) || FleetNames.Distinct(StringComparer.OrdinalIgnoreCase).Count() != FleetNames.Count)
        {
            yield return $"FleetNames: each another one, with 1 to {ProfileName.MaxLength} letters, digits, spaces, '-' or '_'.";
        }
        if (Port is < 1024 or > ushort.MaxValue)
        {
            yield return $"Port: 1024 to {ushort.MaxValue}.";
        }
        if (!Enum.IsDefined(Entry))
        {
            yield return "Entry: Public or Whitelist.";
        }
        if (!Enum.IsDefined(Database))
        {
            yield return "Database: Sqlite or PostgreSql.";
        }
        if (Database == DatabaseKind.PostgreSql && string.IsNullOrWhiteSpace(Connection))
        {
            yield return "Connection: PostgreSql needs one, such as \"Host=localhost;Database=phylum;Username=phylum;Password=...\".";
        }
        if (HeroEditsPerHour is < 0 or > 1000)
        {
            yield return "HeroEditsPerHour: 0 to 1000. 0 is no limit.";
        }
        if (PicturesMegabytes is < 100 or > 1_000_000)
        {
            yield return "PicturesMegabytes: 100 to 1000000.";
        }
        foreach (var problem in GameRules.Problems(Rules, "Rules"))
        {
            yield return problem;
        }
        foreach (var (number, rules) in FleetRules)
        {
            if (!int.TryParse(number, NumberStyles.None, CultureInfo.InvariantCulture, out var which) || which is < 1 or > Fleets.FleetNames.Most || number != which.ToString(CultureInfo.InvariantCulture))
            {
                yield return $"FleetRules: {number} is no fleet. They are called 1 to {Fleets.FleetNames.Most} here.";
            }
            foreach (var problem in GameRules.Problems(rules, $"FleetRules, {number}"))
            {
                yield return problem;
            }
        }
        foreach (var problem in Chat.Problems())
        {
            yield return problem;
        }
        if (BackupEvery < TimeSpan.FromMinutes(10))
        {
            yield return "BackupEvery: ten minutes at least, such as \"1.00:00:00\" for a day.";
        }
        if (BackupsKept < 1)
        {
            yield return "BackupsKept: 1 at least.";
        }
    }
}

internal enum EntryKind
{
    /// <summary>Everybody who has the address.</summary>
    Public,

    /// <summary>Only those whom the admin has allowed, and those who bring a code.</summary>
    Whitelist,
}
