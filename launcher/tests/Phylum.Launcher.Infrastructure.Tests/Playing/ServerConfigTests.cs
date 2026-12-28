using System.Globalization;
using System.Xml.Linq;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Infrastructure.Files;
using Phylum.Launcher.Infrastructure.Playing;

namespace Phylum.Launcher.Infrastructure.Tests.Playing;

public sealed class ServerConfigTests : IDisposable
{
    private readonly TemporaryFolders _temporary = new();

    public void Dispose() => _temporary.Dispose();

    [Fact]
    public void A_home_holds_nothing_back_and_a_hosts_rules_reach_the_server()
    {
        Directory.CreateDirectory(_temporary.Folders.Server);
        var path = Path.Combine(_temporary.Folders.Server, "config.xml");
        ServerConfig.Write(path, ServerSize.Home, ServerRules.Home);
        Assert.Equal(("false", "0"), (Value("CHECK_HERO_COST"), Value("HERO_EDITS_PER_HOUR")));
        Assert.Equal(("false", "true"), (Value("CHECK_LEVELS"), Value("LIVE_LOG")));
        Assert.Null(Value("CHAT_AT_ONCE"));

        ServerConfig.Write(path, ServerSize.Home, new ServerRules
        {
            AreHeroCostsChecked = true,
            AreLevelsChecked = true,
            AreJumpsWatched = true,
            HasLiveLog = false,
            HeroEditsPerHour = 30,
            Chat = new ChatRules { MessagesAtOnce = 4, SecondsBetween = 1.5, MuteMinutes = 2, Lobby = false, BlockedWords = ["darn", "a \"<bad>\" one"] },
        });

        Assert.Equal(("true", "30"), (Value("CHECK_HERO_COST"), Value("HERO_EDITS_PER_HOUR")));
        Assert.Equal(("true", "true", "false"), (Value("CHECK_LEVELS"), Value("WATCH_JUMPS"), Value("LIVE_LOG")));
        Assert.Equal(("4", "1500", "120000", "false"), (Value("CHAT_AT_ONCE"), Value("CHAT_MS_PER_MESSAGE"), Value("CHAT_MUTE_MS"), Value("CHAT_LOBBY")));
        Assert.Equal("darn,a \"<bad>\" one", Value("CHAT_BLOCKED_WORDS"));

        string? Value(string key) => XElement.Load(path).Elements().SingleOrDefault(entry => entry.Attribute("key")!.Value == key)?.Attribute("value")!.Value;
    }

    [Fact]
    public void Every_port_is_there_once_those_for_levels_too()
    {
        Directory.CreateDirectory(_temporary.Folders.Server);
        var path = Path.Combine(_temporary.Folders.Server, "config.xml");
        var levels = ServerConfig.Write(path, new ServerSize(40), ServerRules.Home).Levels;
        var ports = XElement.Load(path).Elements()
            .Where(entry => entry.Attribute("key")!.Value.EndsWith("_PORT", StringComparison.Ordinal))
            .Select(entry => int.Parse(entry.Attribute("value")!.Value, CultureInfo.InvariantCulture))
            .ToList();
        Assert.Equal(9, ports.Distinct().Count());
        Assert.Empty(ports.Intersect(levels));
        Assert.Equal(levels.Distinct(), levels);
        // One that a server on this computer has right now is left out
        Assert.Equal(levels.Order(), levels);
        Assert.Equal(41, levels.Count);
        Assert.Contains(XElement.Load(path).Elements(), entry => entry.Attribute("key")!.Value == "SERVER_LEVEL_PORTS" && entry.Attribute("value")!.Value == string.Join(',', levels));
    }

    [Fact]
    public void Finds_a_program_behind_a_link()
    {
        if (OperatingSystem.IsWindows())
        {
            return;  // Making a link there takes special rights
        }
        var real = Directory.CreateDirectory(Path.Combine(_temporary.Folders.Data, "var", "home", "server")).FullName;
        var link = Path.Combine(_temporary.Folders.Data, "home");
        Directory.CreateSymbolicLink(link, Path.Combine("var", "home"));
        Assert.Equal(RealPath.Of(Path.Combine(real, "recap_server")), RealPath.Of(Path.Combine(link, "server", "recap_server")));
        Assert.NotEqual(RealPath.Of(real), RealPath.Of(Path.Combine(link, "other")));
    }

    [Fact]
    public void Leaves_the_port_free_that_the_game_wants_for_its_levels()
    {
        Directory.CreateDirectory(_temporary.Folders.Server);
        var path = Path.Combine(_temporary.Folders.Server, "config.xml");
        var levels = ServerConfig.Write(path, new ServerSize(40), ServerRules.Home).Levels;
        var ports = XElement.Load(path).Elements()
            .Where(entry => entry.Attribute("key")!.Value.EndsWith("_PORT", StringComparison.Ordinal))
            .Select(entry => int.Parse(entry.Attribute("value")!.Value, CultureInfo.InvariantCulture))
            .ToList();
        Assert.Equal(9, ports.Distinct().Count());
        Assert.Empty(ports.Intersect(levels));
        Assert.Equal(levels.Distinct(), levels);
        // One that a server on this computer has right now is left out
        Assert.Equal(levels.Order(), levels);
        Assert.Equal(41, levels.Count);
        Assert.Contains(XElement.Load(path).Elements(), entry => entry.Attribute("key")!.Value == "SERVER_LEVEL_PORTS" && entry.Attribute("value")!.Value == string.Join(',', levels));
    }
}
