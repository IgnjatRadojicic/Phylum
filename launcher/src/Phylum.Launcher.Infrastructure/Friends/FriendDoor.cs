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

internal sealed partial class FriendDoor(ServerSize size, DoorPort usual, LauncherFolders folders, ISaveStore saves, IRouter router, TimeProvider clock, ILogger<FriendDoor> logger) : IFriendDoor
{
    /// <summary>All of this computer's networks. Only itself in tests.</summary>
    internal IPAddress Networks { get; init; } = IPAddress.Any;

    public async Task<Result<IOpenDoor, HostError>> OpenAsync(Profile host, IServerSession server, Func<Visitor, CancellationToken, Task<bool>> ask, CancellationToken cancellation)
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
        var places = new List<IPEndPoint>();
        if (way.Outside is { } outside)
        {
            places.Add(outside);
        }
        places.AddRange((Networks.Equals(IPAddress.Any) ? HomeAddresses() : [Networks]).Select(address => new IPEndPoint(address, listener.Port)));
        if (places.Count == 0)
        {
            places.Add(new IPEndPoint(IPAddress.Loopback, listener.Port));  // No network at all. Only for a trial on this computer
        }
        return new OpenDoor(size, listener, way, places, host, server, ask, saves, new KnownSaves(folders), folders, clock, logger);
    }

    private QuicLinkListener? OpenListener(PeerIdentity identity)
    {
        foreach (var port in usual.IsFixed ? (int[])[usual.Number] : [usual.Number, 0])
        {
            if (!IsFree(port))
            {
                LogTaken(port);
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
                (entry.Address, network.GatewayAddresses.Any(gateway => gateway.Address.AddressFamily == AddressFamily.InterNetwork && !gateway.Address.Equals(IPAddress.Any))))));

    /// <summary>
    /// For a friend in the same home, or in a private network tool: most routers do not lead back inside. A code holds only few
    /// (<see cref="Invitation.MostPlaces"/>), and a computer can have many that are of no use to a friend, such as those of containers.
    /// </summary>
    internal static IEnumerable<IPAddress> InOrder(IEnumerable<(IPAddress Address, bool HasGateway)> addresses) =>
        addresses.Where(entry => entry.Address.AddressFamily == AddressFamily.InterNetwork && !entry.Address.ToString().StartsWith("169.254.", StringComparison.Ordinal))
            .OrderBy(entry => entry.HasGateway ? 0 : IsOfATool(entry.Address) ? 1 : 2)
            .Select(entry => entry.Address)
            .Distinct();

    /// <summary>100.64.0.0/10, where Tailscale and others have their networks.</summary>
    private static bool IsOfATool(IPAddress address) => address.GetAddressBytes() is [100, >= 64 and <= 127, ..];

    [LoggerMessage(LogLevel.Information, "Open to friends on port {Port}. The router: {Answer}")]
    private partial void LogOpen(int port, RouterAnswer answer);

    [LoggerMessage(LogLevel.Warning, "Another program has the UDP port {Port}")]
    private partial void LogTaken(int port);

    [LoggerMessage(LogLevel.Warning, "Port {Port} could not be opened to friends")]
    private partial void LogCannotOpen(Exception fault, int port);
}
