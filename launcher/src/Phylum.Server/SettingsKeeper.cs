using System.Text;
using System.Text.Encodings.Web;
using System.Text.Json;
using System.Text.Json.Nodes;
using Microsoft.Extensions.Configuration;
using Microsoft.Extensions.Logging;
using Phylum.Launcher.Domain.Servers;
using Phylum.Launcher.Infrastructure;

namespace Phylum.Server;

/// <summary>Reads and changes appsettings.json for the panel. A change counts from the next start.</summary>
/// <param name="running">What the server was started with.</param>
internal sealed partial class SettingsKeeper(LauncherFolders folders, ServerOptions running, ILogger<SettingsKeeper> logger)
{
    private const double LongestHours = 24 * 365;

    private static readonly JsonSerializerOptions Readable = new() { WriteIndented = true, Encoder = JavaScriptEncoder.UnsafeRelaxedJsonEscaping };

    private readonly Lock _gate = new();

    private string File => PlaceIn(folders);

    public static string PlaceIn(LauncherFolders folders) => Path.Combine(folders.Data, "appsettings.json");

    /// <summary>Only this file counts: beside environment variables, one called NAME or PORT would count.</summary>
    /// <exception cref="InvalidDataException"/>
    /// <exception cref="InvalidOperationException"/>
    public static ServerOptions Load(string? text) =>
        (text is null ? new ConfigurationBuilder() : new ConfigurationBuilder().AddJsonStream(new MemoryStream(Encoding.UTF8.GetBytes(text)))).Build().Get<ServerOptions>() ?? new ServerOptions();

    /// <param name="wanted">As JSON. Null: only tell how they are.</param>
    /// <returns>A <see cref="SettingsAnswer"/> as JSON.</returns>
    public string Answer(string? wanted)
    {
        lock (_gate)
        {
            IReadOnlyList<string> problems = [];
            if (wanted is not null)
            {
                try
                {
                    problems = Change(JsonSerializer.Deserialize(wanted, DeskJson.Default.HostSettings) ?? throw new JsonException());
                }
                catch (JsonException)
                {
                    problems = ["Something is missing, or is not what it should be."];
                }
            }
            var now = Read(System.IO.File.Exists(File) ? System.IO.File.ReadAllText(File) : null);
            return JsonSerializer.Serialize(new SettingsAnswer(now, !AreSame(now, Of(running)), problems), DeskJson.Default.SettingsAnswer);
        }
    }

    private static HostSettings Read(string? text) => Of(Load(text));

    private List<string> Change(HostSettings wanted)
    {
        wanted = wanted with { BackupEveryHours = Math.Round(wanted.BackupEveryHours, 2) };
        var before = System.IO.File.Exists(File) ? System.IO.File.ReadAllText(File) : null;
        if (wanted.BackupEveryHours is not (> 0 and <= LongestHours))
        {
            return ["BackupEvery: ten minutes to a year."];
        }
        if (wanted.Address is not null && !ServerAddress.TryCreate(wanted.Address, running.Port, null, out _))
        {
            return ["Address: a domain such as play.example.com, or an internet address. No port and nothing in front of it."];
        }
        string after;
        ServerOptions options;
        try
        {
            var now = Read(before);
            if (AreSame(now, wanted))
            {
                return [];
            }
            after = Merge(before, now, wanted);
            options = Load(after);
        }
        catch (Exception fault) when (fault is JsonException or ArgumentException or FormatException or InvalidDataException or InvalidOperationException)
        {
            return [fault.GetBaseException().Message];
        }
        if (options.Problems().ToList() is { Count: > 0 } problems)
        {
            return problems;
        }
        if (!AreSame(Of(options), wanted))
        {
            // Such as "Chat:Lobby" as one name, which counts as well and which nobody expects here
            return ["The file appsettings.json is written in an unusual way, so the panel leaves it alone. Change it by hand."];
        }
        Write(before, after);
        LogChanged();
        return [];
    }

    /// <summary>Changes only what is different, so what the panel does not know stays, such as the database.</summary>
    private static string Merge(string? text, HostSettings now, HostSettings wanted)
    {
        var file = JsonNode.Parse(text ?? "{}", new JsonNodeOptions { PropertyNameCaseInsensitive = true }, new JsonDocumentOptions { CommentHandling = JsonCommentHandling.Skip, AllowTrailingCommas = true }) as JsonObject
            ?? throw new JsonException("appsettings.json has to begin with { and end with }.");
        var isBackupChanged = now.BackupEveryHours != wanted.BackupEveryHours;
        // Its name and form are others in the file. Set here, it is the same on both sides below
        Put(file, DeskJson.ToObject(now with { BackupEveryHours = wanted.BackupEveryHours }), DeskJson.ToObject(wanted));
        if (isBackupChanged)
        {
            file["BackupEvery"] = TimeSpan.FromHours(wanted.BackupEveryHours).ToString("c");
        }
        return file.ToJsonString(Readable) + "\n";
    }

    private static void Put(JsonObject file, JsonObject now, JsonObject wanted)
    {
        foreach (var (name, value) in wanted)
        {
            if (JsonNode.DeepEquals(now[name], value))
            {
                continue;
            }
            if (value is JsonObject inner)
            {
                if (file[name] is not JsonObject)
                {
                    file[name] = new JsonObject(new JsonNodeOptions { PropertyNameCaseInsensitive = true });
                }
                Put((JsonObject)file[name]!, (JsonObject)now[name]!, inner);
            }
            else if (value is null)
            {
                file.Remove(name);
            }
            else
            {
                file[name] = value.DeepClone();
            }
        }
    }

    private void Write(string? before, string after)
    {
        if (before is not null)
        {
            Save(Path.Combine(folders.Data, "appsettings.before.json"), before);
        }
        Save(File, after);
    }

    /// <summary>All of it or nothing, and for this user alone: a password for the database can be in it.</summary>
    private static void Save(string file, string text)
    {
        var part = file + ".part";
        System.IO.File.Delete(part);
        using (var stream = new FileStream(part, new FileStreamOptions { Mode = FileMode.CreateNew, Access = FileAccess.Write, UnixCreateMode = UnixFileMode.UserRead | UnixFileMode.UserWrite }))
        {
            stream.Write(Encoding.UTF8.GetBytes(text));
            stream.Flush(flushToDisk: true);
        }
        System.IO.File.Move(part, file, overwrite: true);
    }

    private static HostSettings Of(ServerOptions options) => new(options.Name, options.Address, options.Entry.ToString(), options.Guests, [.. options.FleetNames], options.HeroEditsPerHour, options.PicturesMegabytes,
        options.WatchJumps, options.LiveLog, Math.Round(options.BackupEvery.TotalHours, 2), options.BackupsKept,
        new HostChat(options.Chat.MessagesAtOnce, options.Chat.SecondsBetween, options.Chat.LongestMessage, options.Chat.SecondsUntilSameAgain, options.Chat.MuteAfterRefused, options.Chat.MuteMinutes, options.Chat.Lobby,
            [.. options.Chat.BlockedWords], options.Chat.InvitesAtOnce, options.Chat.SecondsBetweenInvites));

    private static bool AreSame(HostSettings one, HostSettings other) => JsonNode.DeepEquals(DeskJson.ToObject(one), DeskJson.ToObject(other));

    [LoggerMessage(LogLevel.Information, "The settings were changed in the panel. They count from the next start")]
    private partial void LogChanged();
}
