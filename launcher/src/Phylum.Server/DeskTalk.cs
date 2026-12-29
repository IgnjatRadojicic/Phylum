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

    /// <summary>What an admin or a moderator can tell the server to do. The settings are not among them.</summary>
    public static readonly IReadOnlySet<string> Orders = new HashSet<string>(StringComparer.Ordinal)
    {
        "address", "invite", "who", "fleets", "players", "waiting", "allow", "remove", "ban", "unban", "mute", "unmute", "newcode", "earlier", "restore", "say",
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

[JsonSourceGenerationOptions(RespectNullableAnnotations = true, RespectRequiredConstructorParameters = true)]
[JsonSerializable(typeof(HostSettings))]
[JsonSerializable(typeof(SettingsAnswer))]
internal sealed partial class DeskJson : JsonSerializerContext
{
    /// <summary>To compare them part by part.</summary>
    public static JsonObject ToObject(HostSettings settings) => (JsonObject)JsonSerializer.SerializeToNode(settings, Default.HostSettings)!;
}
