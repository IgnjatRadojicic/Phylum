using System.Net.Sockets;
using System.Text;
using System.Text.Json;
using System.Text.Json.Nodes;
using System.Text.Json.Serialization;

namespace Phylum.Server;

/// <summary>How orders and settings go to the running server, through a socket that is a file. The panel is built with this same file.</summary>
internal static class DeskTalk
{
    /// <summary>Between the words of an order: a name may have spaces.</summary>
    public const char Between = '\t';

    /// <summary>With nothing behind it, it asks for the settings. With <see cref="HostSettings"/> behind it, it changes them. Only the panel uses it, and only for an admin.</summary>
    public const string Settings = "settings";

    /// <summary>
    /// Those with an account and those who wait, as <see cref="PlayersAnswer"/>, with a <see cref="PlayersQuestion"/> behind it. All about one player, as
    /// <see cref="PlayerPage"/>, with the name behind it. And what they had before, the same way.
    /// </summary>
    public const string Players = "players-data", Player = "player-data", Earlier = "earlier-data";

    /// <summary>The heroes and items of a player, as <see cref="BelongingsAnswer"/>, with the name behind it.</summary>
    public const string Belongings = "belongings-data";

    /// <summary>The backups as <see cref="BackupsAnswer"/>; one more; and back to the one whose name is behind it at the next start, or with nothing behind it after all not. Only for an admin.</summary>
    public const string Backups = "backups-data", BackupNow = "backup-now", BackupRestore = "backup-restore";

    /// <summary>In front of each order of the panel, with <see cref="Admin"/> or <see cref="Moderator"/> and a name: the door writes down who did what, and does not do everything for everybody.</summary>
    public const string As = "as", Admin = "admin", Moderator = "moderator";

    /// <summary>What an admin or a moderator can tell the server to do. The settings are not among them.</summary>
    public static readonly IReadOnlySet<string> Orders = new HashSet<string>(StringComparer.Ordinal)
    {
        "address", "invite", "who", "fleets", "players", "waiting", "allow", "remove", "kick", "note", "ban", "unban", "mute", "unmute", "newcode", "earlier", "restore", "say", "unlock", "lock", "grant", "take", "withdraw",
    };

    /// <returns>The answer, empty if there was none, or null if no server is running there.</returns>
    public static async Task<string?> AskAsync(string place, IEnumerable<string> order, CancellationToken cancellation)
    {
        using var socket = new Socket(AddressFamily.Unix, SocketType.Stream, ProtocolType.Unspecified);
        try
        {
            await socket.ConnectAsync(new UnixDomainSocketEndPoint(place), cancellation);
        }
        catch (SocketException)
        {
            return null;
        }
        await socket.SendAsync(Encoding.UTF8.GetBytes(string.Join(Between, order) + "\n"), cancellation);
        using var reader = new StreamReader(new NetworkStream(socket));
        return (await reader.ReadToEndAsync(cancellation)).TrimEnd('\n');
    }
}

/// <summary>Who gives an order.</summary>
internal sealed record Giver(string Name, bool IsAdmin)
{
    /// <summary>Whoever can open a shell on the server. Nobody in the panel can be called that: names have no brackets.</summary>
    public static readonly Giver Console = new("(console)", IsAdmin: true);
}

/// <summary>What the panel can change in appsettings.json. The names are those in the file. The database is not here: its password stays at the door.</summary>
internal sealed record HostSettings(string Name, string? Address, string Entry, int Guests, IReadOnlyList<string> FleetNames, int HeroEditsPerHour, int PicturesMegabytes,
    bool WatchJumps, bool LiveLog, double BackupEveryHours, int BackupsKept, HostChat Chat,
    IReadOnlyDictionary<string, string> Rules, IReadOnlyDictionary<string, IReadOnlyDictionary<string, string>> FleetRules);

internal sealed record HostChat(int MessagesAtOnce, double SecondsBetween, int LongestMessage, double SecondsUntilSameAgain, int MuteAfterRefused, double MuteMinutes, bool Lobby,
    IReadOnlyList<string> BlockedWords, int InvitesAtOnce, double SecondsBetweenInvites);

/// <param name="Settings">As they are in the file now.</param>
/// <param name="NeedsRestart">The server runs with others still.</param>
/// <param name="Problems">Why nothing was changed.</param>
internal sealed record SettingsAnswer(HostSettings Settings, bool NeedsRestart, IReadOnlyList<string> Problems);

internal enum PlayerFilter
{
    All,
    Here,
    Banned,
    Muted,

    /// <summary>Sent home in the last days.</summary>
    Kicked,
}

internal enum PlayerSort
{
    LastSeen,
    Name,
    Level,

    /// <summary>In levels.</summary>
    Played,

    /// <summary>Here at all.</summary>
    Online,
}

/// <param name="Search">A part of the name. Null: all.</param>
/// <param name="Page">Beginning with 0.</param>
internal sealed record PlayersQuestion(string? Search, PlayerFilter Filter, PlayerSort Sort, bool IsDescending, int Page)
{
    public static readonly PlayersQuestion Usual = new(null, PlayerFilter.All, PlayerSort.LastSeen, IsDescending: true, 0);
}

/// <param name="IsWhitelist">Whether only those who are allowed may join.</param>
/// <param name="Found">How many fit the question. In the list is one page of them.</param>
internal sealed record PlayersAnswer(bool IsWhitelist, PlayerCounts Counts, int Found, IReadOnlyList<PlayerView> Players, IReadOnlyList<WaitingView> Waiting);

/// <param name="Kicked">Lately.</param>
internal sealed record PlayerCounts(int All, int Here, int Waiting, int Banned, int Muted, int Kicked);

/// <param name="Fleet">Where they are right now. Null: not here.</param>
/// <param name="BannedUntil">Null for ever, if they are banned.</param>
/// <param name="AwayUntil">They were sent home, and cannot come back before. Null: they can.</param>
/// <param name="Level">Null: they have no save yet.</param>
/// <param name="Hero">The first one of their squad.</param>
internal sealed record PlayerView(string Name, string? Fleet, bool IsAllowed, DateTime LastSeenAt, bool IsBanned, DateTime? BannedUntil, string? BanReason, DateTime? MutedUntil, DateTime? AwayUntil, int? Level, long PlayedSeconds, long OnlineSeconds, string? Hero);

/// <param name="IsWhitelist">Whether only those who are allowed may join.</param>
/// <param name="Visits">Null: whoever asks may not see them.</param>
internal sealed record PlayerPage(bool IsWhitelist, PlayerView Player, DateTime CreatedAt, PlayerNumbers? Numbers, IReadOnlyList<HistoryView> History, IReadOnlyList<VisitView>? Visits);

internal sealed record PlayerNumbers(int Level, long Experience, long Dna, int Heroes, int LevelsFinished, long Seconds, long Deaths, long Minions, long Lieutenants, long Bosses,
    long DamageDealt, long DamageTaken, long Healing, long PvpSeconds, long Wins, long Losses, long PlayerKills, long PvpDeaths);

/// <param name="Heroes">Null: they have no save yet.</param>
/// <param name="Picks">How many heroes they may still choose.</param>
/// <param name="Room">How many items the bag holds.</param>
/// <param name="Changes">What an admin has given or taken lately. What still waits comes first.</param>
internal sealed record BelongingsAnswer(IReadOnlyList<HeroView>? Heroes, int Picks, int Room, IReadOnlyList<ItemView> Items, IReadOnlyList<ChangeView> Changes);

internal sealed record HeroView(string Name, bool IsInSquad);

/// <param name="Number">For the order "take".</param>
/// <param name="Part">What it is, as in the catalogue.</param>
/// <param name="WornBy">Null: it lies in the bag.</param>
internal sealed record ItemView(int Number, int Part, int Suffix, int Level, int Rarity, string? WornBy);

/// <param name="Id">For the order "withdraw".</param>
/// <param name="Problem">Why it was refused.</param>
internal sealed record ChangeView(long Id, string Name, string Kind, string By, DateTime AskedAt, string State, string? Problem);

/// <param name="Until">How long it holds. Null: for ever, or it does not end.</param>
internal sealed record HistoryView(DateTime At, string Kind, string By, string? Text, DateTime? Until);

/// <param name="Until">When they were last seen, if they are still here.</param>
internal sealed record VisitView(string Fleet, DateTime From, DateTime Until);

/// <param name="Number">With an @ in front it can take the name's place: two who wait can have the same one.</param>
/// <param name="KeyStart">Tells those two apart.</param>
internal sealed record WaitingView(int Number, string Name, DateTime AskedAt, string KeyStart, bool IsKnown);

/// <param name="IsBusy">Whether one is being made right now.</param>
/// <param name="CanGoBack">Not if the accounts are in a database of their own: the progress alone would not fit them.</param>
/// <param name="Last">How it went when somebody last went back to one.</param>
internal sealed record BackupsAnswer(bool IsBusy, bool CanGoBack, double EveryHours, int Kept, IReadOnlyList<BackupView> Packs, RestoreView? Last);

/// <param name="Players">Whose progress is in it. Null: it is damaged.</param>
internal sealed record BackupView(string Name, DateTime At, long Bytes, int? Players);

/// <param name="Problem">Null: it worked.</param>
/// <param name="Aside">The folder in the server's data with all that was there before. Nobody deletes it but the host.</param>
internal sealed record RestoreView(string Name, DateTime At, string? Problem, string? Aside = null);

/// <param name="Number">For the order "restore".</param>
internal sealed record EarlierView(int Number, DateTime Taken, int Level, int Dna, int Heroes, int LevelsFinished);

[JsonSourceGenerationOptions(RespectNullableAnnotations = true, RespectRequiredConstructorParameters = true)]
[JsonSerializable(typeof(HostSettings))]
[JsonSerializable(typeof(SettingsAnswer))]
[JsonSerializable(typeof(PlayersQuestion))]
[JsonSerializable(typeof(PlayersAnswer))]
[JsonSerializable(typeof(PlayerPage))]
[JsonSerializable(typeof(BelongingsAnswer))]
[JsonSerializable(typeof(BackupsAnswer))]
[JsonSerializable(typeof(RestoreView))]
[JsonSerializable(typeof(IReadOnlyList<EarlierView>))]
internal sealed partial class DeskJson : JsonSerializerContext
{
    /// <summary>To compare them part by part.</summary>
    public static JsonObject ToObject(HostSettings settings) => (JsonObject)JsonSerializer.SerializeToNode(settings, Default.HostSettings)!;
}
