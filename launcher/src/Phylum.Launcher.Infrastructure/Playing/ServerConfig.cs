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

    public static ServerPorts Write(string path, ServerSize size)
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
