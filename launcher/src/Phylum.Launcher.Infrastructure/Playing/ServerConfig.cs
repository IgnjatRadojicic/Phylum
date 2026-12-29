using System.Globalization;
using System.Net;
using System.Net.NetworkInformation;
using System.Net.Sockets;
using System.Xml.Linq;
using Phylum.Launcher.Application.Playing;

namespace Phylum.Launcher.Infrastructure.Playing;

/// <summary>The server's <c>config.xml</c>, written anew at every start.</summary>
internal static class ServerConfig
{
    private const string Web = "SERVER_HTTP_PORT", Redirector = "SERVER_REDIRECTOR_PORT", Quality = "SERVER_QOS_PORT", Levels = "SERVER_LEVEL_PORTS";

    /// <summary>The ports that the server opens, and where we would like them.</summary>
    private static readonly (string Name, int Port)[] Wanted =
    [
        (Redirector, 42127),
        ("SERVER_BLAZE_PORT", 10041),
        ("SERVER_PSS_PORT", 8443),
        ("SERVER_TICK_PORT", 8999),
        ("SERVER_TELEMETRY_PORT", 9988),
        (Quality, 3660),  // Usually 3659, where the first level is. On Windows the server does not notice that a port is taken
        (Web, 8081),  // The game wants port 80, but on Linux that one is for administrators. Our hook leads it here
        ("SERVER_HTTP_TELEMETRY_PORT", 8080),
        ("SERVER_HTTP_QOS_PORT", 17502),
    ];

    /// <summary>The first is the one that the game asks for. Below the numbers that systems hand out by themselves.</summary>
    private static readonly IEnumerable<int> WantedLevels = Enumerable.Range(3661, 1000).Prepend(3659);

    /// <summary>
    /// Whether a server of ours could be on this port: one of those above, or one that a system hands out by itself. Such a server names the ports
    /// that a guest's launcher opens on the guest's computer, and must not get to stand where another program of theirs usually is.
    /// </summary>
    public static bool CanBeOurs(int port) => port is >= 32768 and <= ushort.MaxValue || Wanted.Any(one => one.Port == port) || WantedLevels.Contains(port);

    public static ServerPorts Write(string path, ServerSize size, ServerRules rules)
    {
        var (ports, levels) = ChoosePorts(size.Levels);
        var values = new Dictionary<string, string>
        {
            ["SKIP_LAUNCHER"] = "true",  // The game's own start page, which would ask for one more click
            ["SINGLEPLAYER_ONLY"] = "true",
            ["SERVER_HOST"] = "127.0.0.1",
            ["STORAGE_PATH"] = "storage/",
            [Levels] = string.Join(',', levels),
        };
        foreach (var (name, value) in Of(rules))
        {
            values[name] = value;
        }
        foreach (var (name, port) in ports)
        {
            values[name] = port.ToString(CultureInfo.InvariantCulture);
        }
        new XElement("configs", values.Select(value =>
            new XElement("config", new XAttribute("key", value.Key), new XAttribute("value", value.Value)))).Save(path);
        return new ServerPorts(ports[Web], ports[Redirector])
        {
            Connections = [.. ports.Where(port => port.Key != Quality).Select(port => port.Value)],
            Quality = ports[Quality],
            Levels = levels,
        };
    }

    /// <summary>The server's own values, without any of these, are those of a home.</summary>
    private static IEnumerable<(string Name, string Value)> Of(ServerRules rules)
    {
        yield return ("CHECK_HERO_COST", rules.AreHeroCostsChecked ? "true" : "false");
        yield return ("CHECK_LEVELS", rules.AreLevelsChecked ? "true" : "false");
        yield return ("WATCH_JUMPS", rules.AreJumpsWatched ? "true" : "false");
        yield return ("LIVE_LOG", rules.HasLiveLog ? "true" : "false");
        yield return ("HERO_EDITS_PER_HOUR", Number(rules.HeroEditsPerHour));
        foreach (var (name, value) in rules.Game)
        {
            yield return ("RULE_" + name, value);
        }
        if (rules.Chat is not { } chat)
        {
            yield break;
        }
        yield return ("CHAT_AT_ONCE", Number(chat.MessagesAtOnce));
        yield return ("CHAT_MS_PER_MESSAGE", Milliseconds(chat.SecondsBetween));
        yield return ("CHAT_LONGEST", Number(chat.LongestMessage));
        yield return ("CHAT_SAME_AGAIN_MS", Milliseconds(chat.SecondsUntilSameAgain));
        yield return ("CHAT_MUTE_AFTER", Number(chat.MuteAfterRefused));
        yield return ("CHAT_MUTE_MS", Milliseconds(chat.MuteMinutes * 60));
        yield return ("CHAT_LOBBY", chat.Lobby ? "true" : "false");
        yield return ("CHAT_BLOCKED_WORDS", string.Join(',', chat.BlockedWords));
        yield return ("CHAT_INVITES_AT_ONCE", Number(chat.InvitesAtOnce));
        yield return ("CHAT_MS_PER_INVITE", Milliseconds(chat.SecondsBetweenInvites));

        static string Number(int value) => value.ToString(CultureInfo.InvariantCulture);
        static string Milliseconds(double seconds) => (seconds * 1000).ToString("0", CultureInfo.InvariantCulture);
    }

    /// <summary>
    /// Another program may have a port already. Then any free one does. A level takes the next number instead: a friend's
    /// computer needs the same one free as well, and those we would like are the most likely to be.
    /// </summary>
    private static (Dictionary<string, int> Ports, IReadOnlyList<int> Levels) ChoosePorts(int levels)
    {
        var computer = IPGlobalProperties.GetIPGlobalProperties();
        var taken = computer.GetActiveTcpListeners().Concat(computer.GetActiveUdpListeners()).Select(end => end.Port).ToHashSet();
        int[] free = [.. WantedLevels.Except(Wanted.Select(port => port.Port)).Where(taken.Add).Take(levels)];
        var ports = Wanted.ToDictionary(port => port.Name, port =>
        {
            var chosen = port.Port;
            while (!taken.Add(chosen) || !CanOpen(chosen))
            {
                chosen = FreePort();
            }
            return chosen;
        });
        return (ports, free);
    }

    /// <summary>Windows keeps some ports for itself, for example for Hyper-V, and lists them nowhere among those in use.</summary>
    private static bool CanOpen(int port)
    {
        try
        {
            using var connections = new TcpListener(IPAddress.Loopback, port);
            connections.Start();
            using var packets = new UdpClient(new IPEndPoint(IPAddress.Loopback, port));
            return true;
        }
        catch (SocketException)
        {
            return false;
        }
    }

    private static int FreePort()
    {
        using var probe = new TcpListener(IPAddress.Loopback, 0);
        probe.Start();
        return ((IPEndPoint)probe.LocalEndpoint).Port;
    }
}
