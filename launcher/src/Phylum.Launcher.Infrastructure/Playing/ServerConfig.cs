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
    private const string Web = "SERVER_HTTP_PORT", Redirector = "SERVER_REDIRECTOR_PORT", Quality = "SERVER_QOS_PORT";

    /// <summary>The ports that the server opens, and where we would like them.</summary>
    private static readonly (string Name, int Port)[] Wanted =
    [
        (Redirector, 42127),
        ("SERVER_BLAZE_PORT", 10041),
        ("SERVER_PSS_PORT", 8443),
        ("SERVER_TICK_PORT", 8999),
        ("SERVER_TELEMETRY_PORT", 9988),
        // Usually 3659, but the game wants its levels there. On Windows it does not notice that the port is taken
        (Quality, 3660),
        (Web, 8081),  // The game wants port 80, but on Linux that one is for administrators. Our hook leads it here
        ("SERVER_HTTP_TELEMETRY_PORT", 8080),
        ("SERVER_HTTP_QOS_PORT", 17502),
    ];

    public static ServerPorts Write(string path)
    {
        var ports = ChoosePorts();
        var values = new Dictionary<string, string>
        {
            ["SKIP_LAUNCHER"] = "true",  // The game's own start page, which would ask for one more click
            ["SINGLEPLAYER_ONLY"] = "true",
            ["SERVER_HOST"] = "127.0.0.1",
            ["STORAGE_PATH"] = "storage/",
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
        };
    }

    /// <summary>Another program may have a port already. Then any free one does.</summary>
    private static Dictionary<string, int> ChoosePorts()
    {
        var computer = IPGlobalProperties.GetIPGlobalProperties();
        var taken = computer.GetActiveTcpListeners().Concat(computer.GetActiveUdpListeners()).Select(end => end.Port).ToHashSet();
        return Wanted.ToDictionary(port => port.Name, port =>
        {
            var chosen = port.Port;
            while (!taken.Add(chosen) || !CanOpen(chosen))
            {
                chosen = FreePort();
            }
            return chosen;
        });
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
