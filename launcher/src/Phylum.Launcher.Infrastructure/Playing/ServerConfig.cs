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

    /// <summary>One for each player of a host with three friends, should all of them play alone.</summary>
    private static readonly int[] WantedLevels = [3659, 3661, 3662, 3663];

    public static ServerPorts Write(string path)
    {
        var (ports, levels) = ChoosePorts();
        var values = new Dictionary<string, string>
        {
            ["SKIP_LAUNCHER"] = "true",  // The game's own start page, which would ask for one more click
            ["SINGLEPLAYER_ONLY"] = "true",
            ["SERVER_HOST"] = "127.0.0.1",
            ["STORAGE_PATH"] = "storage/",
            [Levels] = string.Join(',', levels),
        };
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

    /// <summary>
    /// Another program may have a port already. Then any free one does. For a level it is left out instead, because a friend's
    /// computer needs the same number free as well, and those we would like are the most likely to be.
    /// </summary>
    private static (Dictionary<string, int> Ports, IReadOnlyList<int> Levels) ChoosePorts()
    {
        var computer = IPGlobalProperties.GetIPGlobalProperties();
        var taken = computer.GetActiveTcpListeners().Concat(computer.GetActiveUdpListeners()).Select(end => end.Port).ToHashSet();
        int[] free = [.. WantedLevels.Where(taken.Add)];
        var ports = Wanted.ToDictionary(port => port.Name, port =>
        {
            var chosen = port.Port;
            while (!taken.Add(chosen))
            {
                chosen = FreePort();
            }
            return chosen;
        });
        return (ports, free.Length > 0 ? free : [FreePort()]);
    }

    private static int FreePort()
    {
        using var probe = new TcpListener(IPAddress.Loopback, 0);
        probe.Start();
        return ((IPEndPoint)probe.LocalEndpoint).Port;
    }
}
