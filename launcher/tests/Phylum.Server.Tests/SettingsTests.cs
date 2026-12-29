using System.Globalization;
using System.Text.Json;
using System.Text.Json.Nodes;
using System.Text.RegularExpressions;
using Microsoft.Extensions.Logging.Abstractions;
using Phylum.Launcher.Application.Playing;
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

    [Fact]
    public void The_rules_of_the_game_are_written_as_somebody_would_by_hand()
    {
        System.IO.File.WriteAllText(File, """{ "Rules": { "experience": "2.50", "Pvp": true }, "FleetRules": { "2": { "Dna": 1 } } }""");
        var keeper = Keeper();
        var now = Ask(keeper, null).Settings;
        Assert.Equal(("Experience", "2.5"), Assert.Single(now.Rules) is var only ? (only.Key, only.Value) : default);  // PvP is on anyway
        Assert.Equal("1", now.FleetRules["2"]["Dna"]);  // For a fleet that is a choice: the server can have another one

        var after = Ask(keeper, now with
        {
            Rules = new Dictionary<string, string> { ["Dna"] = "3", ["Welcome"] = "007", ["Pvp"] = "false" },
            FleetRules = new Dictionary<string, IReadOnlyDictionary<string, string>> { ["2"] = new Dictionary<string, string> { ["EnemyHealth"] = "0.5" }, ["3"] = new Dictionary<string, string>() },
        });

        Assert.Empty(after.Problems);
        var file = JsonNode.Parse(System.IO.File.ReadAllText(File))!;
        Assert.Equal((3.0, "007", false, 0.5), (file["Rules"]!["Dna"]!.GetValue<double>(), file["Rules"]!["Welcome"]!.GetValue<string>(), file["Rules"]!["Pvp"]!.GetValue<bool>(), file["FleetRules"]!["2"]!["EnemyHealth"]!.GetValue<double>()));
        Assert.Null(file["Rules"]!["Experience"]);
        Assert.Null(file["FleetRules"]!["3"]);
        var rules = SettingsKeeper.Load(System.IO.File.ReadAllText(File)).AllRules;
        Assert.Equal(["Dna", "Pvp", "Welcome"], rules[0].Game.Keys);
        Assert.Equal(["Dna", "EnemyHealth", "Pvp", "Welcome"], rules[1].Game.Keys);

        Assert.Empty(Ask(keeper, after.Settings with { Rules = new Dictionary<string, string>(), FleetRules = new Dictionary<string, IReadOnlyDictionary<string, string>>() }).Problems);
        Assert.DoesNotContain("Rules", System.IO.File.ReadAllText(File), StringComparison.Ordinal);
    }

    [Theory]
    [InlineData("Rules", "Experience", "1000")]
    [InlineData("Rules", "Experience", "1,5")]
    [InlineData("Rules", "Experience", "NaN")]
    [InlineData("Rules", "EnemyHealth", "0")]
    [InlineData("Rules", "Revivals", "1.5")]
    [InlineData("Rules", "Pvp", "maybe")]
    [InlineData("Rules", "HeroDamage", "5")]
    [InlineData("Rules", "Welcome", "two\nlines")]
    [InlineData("0", "Dna", "2")]
    [InlineData("9", "Dna", "2")]
    [InlineData("02", "Dna", "2")]
    [InlineData("2", "Dna", "-1")]
    public void A_rule_that_cannot_be_is_refused(string where, string name, string value)
    {
        var keeper = Keeper();
        var rule = new Dictionary<string, string> { [name] = value };
        var now = Ask(keeper, null).Settings;
        Assert.NotEmpty(Ask(keeper, where == "Rules" ? now with { Rules = rule } : now with { FleetRules = new Dictionary<string, IReadOnlyDictionary<string, string>> { [where] = rule } }).Problems);
        Assert.False(System.IO.File.Exists(File));
    }

    /// <summary>Two lists of the same, in two languages. They must not drift apart.</summary>
    [Fact]
    public void The_game_server_knows_the_same_rules_with_the_same_limits()
    {
        var folder = AppContext.BaseDirectory;
        while (!Directory.Exists(Path.Combine(folder, "darkspore_server")))
        {
            folder = Path.GetDirectoryName(folder)!;
        }
        var source = System.IO.File.ReadAllText(Path.Combine(folder, "darkspore_server", "source", "game", "gamerules.cpp"));
        var theirs = Regex.Matches(source, """Take\(value\("(\w+)"\), rules\.\w+(?:, (-?[\d.']+)[fu]*, (-?[\d.']+)[fu]*)?\);""").ToDictionary(line => line.Groups[1].Value, line => (Number(line.Groups[2]), Number(line.Groups[3])));

        Assert.Equal(GameRules.All.Where(rule => rule.Kind != GameRuleKind.Text).ToDictionary(rule => rule.Name, rule => (rule.Least, rule.Most)), theirs);
        Assert.Contains("value(\"Welcome\")", source, StringComparison.Ordinal);

        static double Number(Group group) => group.Success ? double.Parse(group.Value.Replace("'", "", StringComparison.Ordinal), CultureInfo.InvariantCulture) : 0;
    }

    private SettingsKeeper Keeper() => new(_folders, SettingsKeeper.Load(System.IO.File.Exists(File) ? System.IO.File.ReadAllText(File) : null), NullLogger<SettingsKeeper>.Instance);

    private static SettingsAnswer Ask(SettingsKeeper keeper, HostSettings? wanted) =>
        JsonSerializer.Deserialize(keeper.Answer(wanted is null ? null : JsonSerializer.Serialize(wanted, DeskJson.Default.HostSettings)), DeskJson.Default.SettingsAnswer)!;
}
