using System.Text.Json;
using Microsoft.Extensions.Logging.Abstractions;
using Phylum.Launcher.Infrastructure;

namespace Phylum.Server.Tests;

/// <summary>What the panel changes in appsettings.json.</summary>
public sealed class SettingsTests : IDisposable
{
    private readonly string _folder = Directory.CreateTempSubdirectory("phylum-settings-").FullName;
    private readonly LauncherFolders _folders;

    public SettingsTests() => _folders = new LauncherFolders(_folder, _folder, _folder);

    private string File => SettingsKeeper.PlaceIn(_folders);

    public void Dispose() => Directory.Delete(_folder, recursive: true);

    [Fact]
    public void Only_what_is_different_is_written_and_the_rest_stays()
    {
        System.IO.File.WriteAllText(File, """
            {
              // mine
              "name": "Old Name", "Database": "PostgreSql", "Connection": "Password=secret", "Logging": { "LogLevel": { "Default": "Debug" } }, "Chat": { "Lobby": false, },
            }
            """);
        var keeper = Keeper();
        var now = Ask(keeper, null);
        Assert.False(now.NeedsRestart);
        Assert.DoesNotContain("secret", keeper.Answer(null), StringComparison.Ordinal);

        var wanted = now.Settings with
        {
            Name = "New Name", Address = "play.example.com", Entry = "Public", FleetNames = ["Alpha", "Omega"], BackupEveryHours = 12,
            Chat = now.Settings.Chat with { BlockedWords = ["öde"], SecondsBetween = 2.5 },
        };
        var after = Ask(keeper, wanted);

        Assert.Empty(after.Problems);
        Assert.True(after.NeedsRestart);
        var options = SettingsKeeper.Load(System.IO.File.ReadAllText(File));
        Assert.Equal(("New Name", "Password=secret", EntryKind.Public, TimeSpan.FromHours(12)), (options.Name, options.Connection, options.Entry, options.BackupEvery));
        Assert.Equal((false, 2.5, "öde", 2), (options.Chat.Lobby, options.Chat.SecondsBetween, options.Chat.BlockedWords.Single(), options.FleetNames.Count));
        Assert.Contains("\"Debug\"", System.IO.File.ReadAllText(File), StringComparison.Ordinal);
        Assert.DoesNotContain("Guests", System.IO.File.ReadAllText(File), StringComparison.Ordinal);  // As it usually is
        Assert.Contains("// mine", System.IO.File.ReadAllText(Path.Combine(_folder, "appsettings.before.json")), StringComparison.Ordinal);
        Assert.Equal(UnixFileMode.UserRead | UnixFileMode.UserWrite, System.IO.File.GetUnixFileMode(File));

        Assert.True(Ask(keeper, wanted with { Address = null, FleetNames = [] }).Problems.Count == 0);
        Assert.Empty(SettingsKeeper.Load(System.IO.File.ReadAllText(File)).FleetNames);
        Assert.False(Ask(Keeper(), null).NeedsRestart);  // Started anew with them
    }

    [Fact]
    public void What_is_wrong_changes_nothing()
    {
        System.IO.File.WriteAllText(File, """{ "Name": "Mine" }""");
        var keeper = Keeper();
        var now = Ask(keeper, null).Settings;
        foreach (var wrong in new[]
        {
            now with { Name = "" }, now with { Guests = 17 }, now with { Entry = "Everybody" }, now with { Entry = "7" }, now with { Address = "https://play.example.com" }, now with { Address = "" },
            now with { FleetNames = ["A", "a"] }, now with { BackupEveryHours = 0.01 }, now with { BackupEveryHours = 1e300 }, now with { BackupEveryHours = -1 }, now with { BackupsKept = 0 },
            now with { Chat = now.Chat with { LongestMessage = 0 } }, now with { Chat = now.Chat with { BlockedWords = ["a,b"] } }, now with { Chat = now.Chat with { SecondsBetween = -1 } },
        })
        {
            Assert.NotEmpty(Ask(keeper, wrong).Problems);
        }
        foreach (var broken in new[] { "", "{}", "null", "[1]", """{"Name":null}""", keeper.Answer(null) })
        {
            Assert.NotEmpty(JsonSerializer.Deserialize(keeper.Answer(broken), DeskJson.Default.SettingsAnswer)!.Problems);
        }
        Assert.Equal("""{ "Name": "Mine" }""", System.IO.File.ReadAllText(File));
    }

    [Fact]
    public void A_file_that_does_not_do_what_it_seems_to_is_left_alone()
    {
        const string Text = """{ "Chat:Lobby": false }""";
        System.IO.File.WriteAllText(File, Text);
        var keeper = Keeper();
        var now = Ask(keeper, null).Settings;
        Assert.False(now.Chat.Lobby);

        Assert.NotEmpty(Ask(keeper, now with { Chat = now.Chat with { Lobby = true } }).Problems);

        Assert.Equal(Text, System.IO.File.ReadAllText(File));
    }

    [Fact]
    public void It_works_without_a_file()
    {
        var keeper = Keeper();
        Assert.Empty(Ask(keeper, Ask(keeper, null).Settings).Problems);
        Assert.False(System.IO.File.Exists(File));

        Assert.True(Ask(keeper, Ask(keeper, null).Settings with { Guests = 8 }).NeedsRestart);

        Assert.Equal(8, SettingsKeeper.Load(System.IO.File.ReadAllText(File)).Guests);
    }

    private SettingsKeeper Keeper() => new(_folders, SettingsKeeper.Load(System.IO.File.Exists(File) ? System.IO.File.ReadAllText(File) : null), NullLogger<SettingsKeeper>.Instance);

    private static SettingsAnswer Ask(SettingsKeeper keeper, HostSettings? wanted) =>
        JsonSerializer.Deserialize(keeper.Answer(wanted is null ? null : JsonSerializer.Serialize(wanted, DeskJson.Default.HostSettings)), DeskJson.Default.SettingsAnswer)!;
}
