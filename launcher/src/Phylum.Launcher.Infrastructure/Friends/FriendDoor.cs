using System.Net;
using System.Net.NetworkInformation;
using System.Net.Sockets;
using Microsoft.Extensions.Logging;
using Phylum.Launcher.Application.Common;
using Phylum.Launcher.Application.Friends;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Launcher.Quic;

namespace Phylum.Launcher.Infrastructure.Friends;

internal sealed partial class FriendDoor(LauncherFolders folders, ISaveStore saves, FriendService friends, IRouter router, TimeProvider clock, ILogger<FriendDoor> logger) : IFriendDoor
{
    /// <summary>The same each time, so that a port opened by hand stays right. If it is taken, any other does.</summary>
    internal int UsualPort { get; init; } = Port;

    private const int Port = 42200;

    /// <summary>All of this computer's networks. Only itself in tests.</summary>
    internal IPAddress Networks { get; init; } = IPAddress.Any;

    public async Task<Result<IOpenDoor, HostError>> OpenAsync(Profile host, IServerSession server, Func<Visitor, CancellationToken, Task<HostAnswer>> ask, CancellationToken cancellation)
    {
        if (OpenListener(new PeerIdentity(host.Key.ToArray())) is not { } listener)
        {
            return HostError.NoEncryption;
        }
        RouterDoor way;
        try
        {
            way = await router.OpenAsync(listener.Port, cancellation);
        }
        catch
        {
            await listener.DisposeAsync();
            throw;
        }
        LogOpen(listener.Port, way.Answer);
        LogPlaces(string.Join(", ", Places().Take(Invitation.MostPlaces)));
        return new OpenDoor(listener, way, Places, host, server, ask, saves, friends, new KnownSaves(folders), folders, clock, logger);

        // Looked up anew for each code: this computer may have been carried to another network meanwhile
        IReadOnlyList<IPEndPoint> Places()
        {
            var home = (Networks.Equals(IPAddress.Any) ? HomeAddresses() : [Networks]).Select(address => new IPEndPoint(address, listener.Port));
            IReadOnlyList<IPEndPoint> all = [.. (way.Outside is { } outside ? home.Prepend(outside) : home).Distinct()];
            return all.Count > 0 ? all : [new IPEndPoint(IPAddress.Loopback, listener.Port)];  // No network at all. Only for a trial on this computer
        }
    }

    /// <summary>Where a door of this computer would be, for a friend in the same home or in a private network tool.</summary>
    public static IEnumerable<IPEndPoint> OwnPlaces() => HomeAddresses().Select(address => new IPEndPoint(address, Port)).Where(place => Ways.Of(place) != Way.Internet);

    /// <summary>
    /// The same for a caller: from the internet they come out of any port, but their door has the usual one. What they say themselves may
    /// only be in a home or a tool, and only at our port. Else they could have us call at a stranger's computer, or at a printer.
    /// </summary>
    public static IReadOnlyList<IPEndPoint> PlacesOf(IPAddress caller, IReadOnlyList<string>? told) =>
        [new IPEndPoint(caller.IsIPv4MappedToIPv6 ? caller.MapToIPv4() : caller, Port), .. Wire.PlacesOf(told).Where(place => place.Port == Port && Ways.Of(place) != Way.Internet).Take(Invitation.MostPlaces)];

    private QuicLinkListener? OpenListener(PeerIdentity identity)
    {
        foreach (var port in (int[])[UsualPort, 0])
        {
            if (!IsFree(port))
            {
                continue;
            }
            try
            {
                return QuicLinkListener.Open(identity, new IPEndPoint(Networks, port));
            }
            catch (Exception fault) when (fault is not OutOfMemoryException)
            {
                LogCannotOpen(fault, port);  // The port, or the library: it is missing, or not for this computer
            }
        }
        return null;
    }

    /// <summary>The library shares a port with another program that uses it, and then either of them gets a friend's call.</summary>
    private bool IsFree(int port)
    {
        try
        {
            using var probe = new Socket(AddressFamily.InterNetwork, SocketType.Dgram, ProtocolType.Udp) { ExclusiveAddressUse = true };
            probe.Bind(new IPEndPoint(Networks, port));
            return true;
        }
        catch (SocketException)
        {
            return false;
        }
    }

    private static IEnumerable<IPAddress> HomeAddresses() => InOrder(
        NetworkInterface.GetAllNetworkInterfaces()
            .Where(network => network.OperationalStatus == OperationalStatus.Up && network.NetworkInterfaceType != NetworkInterfaceType.Loopback)
            .Select(network => network.GetIPProperties())
            .SelectMany(network => network.UnicastAddresses.Select(entry =>
                (entry.Address, network.GatewayAddresses.Any(gateway => gateway.Address.AddressFamily == AddressFamily.InterNetwork && !gateway.Address.Equals(IPAddress.Any))))),
        OutwardAddress());

    /// <summary>
    /// For a friend in the same home, or in a private network tool: most routers do not lead back inside. A code holds only few
    /// (<see cref="Invitation.MostPlaces"/>), and a computer can have many: several in one home, and those of containers. So first one
    /// in the home, then the tool's, and only then the rest.
    /// </summary>
    /// <param name="outward">The one that the way to the internet uses, if we know it.</param>
    internal static IEnumerable<IPAddress> InOrder(IEnumerable<(IPAddress Address, bool HasGateway)> addresses, IPAddress? outward)
    {
        var usable = addresses.Where(entry => entry.Address.AddressFamily == AddressFamily.InterNetwork && !entry.Address.ToString().StartsWith("169.254.", StringComparison.Ordinal)).ToList();
        var home = usable.Where(entry => entry.HasGateway && !IsOfATool(entry.Address)).Select(entry => entry.Address).ToList();
        var first = home.Find(address => address.Equals(outward)) ?? home.FirstOrDefault();
        return usable.OrderBy(entry => entry.Address.Equals(first) ? 0 : IsOfATool(entry.Address) ? 1 : entry.HasGateway ? 2 : 3)
            .Select(entry => entry.Address)
            .Distinct();
    }

    /// <summary>No packet is sent: the system only chooses the way.</summary>
    private static IPAddress? OutwardAddress()
    {
        try
        {
            using var probe = new Socket(AddressFamily.InterNetwork, SocketType.Dgram, ProtocolType.Udp);
            probe.Connect(IPAddress.Parse("192.0.2.1"), 9);  // One that is nobody's, for documents
            return ((IPEndPoint)probe.LocalEndPoint!).Address;
        }
        catch (SocketException)
        {
            return null;  // No network
        }
    }

    /// <summary>100.64.0.0/10, where Tailscale and others have their networks.</summary>
    private static bool IsOfATool(IPAddress address) => address.GetAddressBytes() is [100, >= 64 and <= 127, ..];

    [LoggerMessage(LogLevel.Information, "Open to friends on port {Port}. The router: {Answer}")]
    private partial void LogOpen(int port, RouterAnswer answer);

    [LoggerMessage(LogLevel.Information, "Where friends will look for this computer: {Places}")]
    private partial void LogPlaces(string places);

    [LoggerMessage(LogLevel.Warning, "Port {Port} could not be opened to friends")]
    private partial void LogCannotOpen(Exception fault, int port);
}
