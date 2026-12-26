using System.Buffers.Binary;
using System.Net;
using System.Net.Sockets;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Quic;

namespace Phylum.Launcher.Infrastructure.Friends;

/// <summary>
/// The friend's end: stands in for the host's server on this computer, on the same ports. The game talks to it as if the
/// server were here.
/// </summary>
internal sealed class GuestRelay : IAsyncDisposable
{
    /// <summary>Our hook in the game can change so many ports (client_hook/hook.cpp).</summary>
    private const int MostChanges = 8;

    /// <summary>So that a fault that stays does not keep the processor busy.</summary>
    private static readonly TimeSpan AfterFault = TimeSpan.FromMilliseconds(20);

    private readonly QuicLink _link;
    private readonly CancellationTokenSource _stop = new();
    private readonly List<Socket> _open = [];
    private readonly List<Task> _running = [];
    private readonly PacketPort?[] _packets;
    private int _isDisposed;

    private GuestRelay(QuicLink link, int packetPorts) => (_link, _packets) = (link, new PacketPort?[packetPorts]);

    /// <summary>For our own game: the host's ports, and those that had to move because something here has them.</summary>
    public ServerPorts Ports { get; private set; } = null!;

    /// <param name="taken">Hears which port another program has.</param>
    /// <returns>Null if another program has a port that cannot be moved, such as another server of ours.</returns>
    public static async Task<GuestRelay?> OpenAsync(QuicLink link, ServerPorts host, Action<int>? taken = null)
    {
        var ports = PacketHead.PortsOf(host);
        var relay = new GuestRelay(link, ports.Count);
        for (var i = 0; i < ports.Count; ++i)
        {
            try
            {
                relay.TakePackets((byte)i, ports[i]);
            }
            catch (SocketException) when (i == 0)
            {
                // Only the game's own measuring. It goes on without
            }
            catch (SocketException)
            {
                taken?.Invoke(ports[i]);
                await relay.DisposeAsync();
                return null;  // Better now than to stand before a level that never loads
            }
        }
        var moved = new Dictionary<int, int>();
        try
        {
            foreach (var port in host.Connections)
            {
                var here = relay.TakeConnections(port);
                if (here != port)
                {
                    moved.Add(port, here);
                }
            }
        }
        catch (SocketException)
        {
            await relay.DisposeAsync();
            return null;
        }
        relay.Ports = host with { Moved = moved };
        if (relay.Ports.Changes.Count > MostChanges)
        {
            await relay.DisposeAsync();
            return null;
        }
        link.DatagramReceived = relay.Bring;
        return relay;
    }

    public async ValueTask DisposeAsync()
    {
        if (Interlocked.Exchange(ref _isDisposed, 1) != 0)
        {
            return;
        }
        _link.DatagramReceived = null;
        await _stop.CancelAsync();
        foreach (var socket in _open)
        {
            socket.Dispose();
        }
        await Task.WhenAll(_running);
        _stop.Dispose();
    }

    private int TakeConnections(int port)
    {
        var socket = new Socket(AddressFamily.InterNetwork, SocketType.Stream, ProtocolType.Tcp);
        _open.Add(socket);
        if (OperatingSystem.IsWindows())
        {
            socket.ExclusiveAddressUse = true;  // Else two programs can have the same port, and either may get the game
        }
        try
        {
            socket.Bind(new IPEndPoint(IPAddress.Loopback, port));
        }
        catch (SocketException)
        {
            socket.Bind(new IPEndPoint(IPAddress.Loopback, 0));
        }
        socket.Listen();
        _running.Add(AcceptAsync(socket, port));
        return ((IPEndPoint)socket.LocalEndPoint!).Port;
    }

    private async Task AcceptAsync(Socket socket, int port)
    {
        var open = new List<Task>();
        while (true)
        {
            try
            {
                var connection = await socket.AcceptAsync(_stop.Token);
                open.RemoveAll(task => task.IsCompleted);
                open.Add(CarryAsync(connection, port));
            }
            catch (SocketException) when (!_stop.IsCancellationRequested)
            {
                await Task.Delay(AfterFault);  // One that broke off before we had it. The next one may be well
            }
            catch (Exception fault) when (fault is SocketException or ObjectDisposedException or OperationCanceledException)
            {
                await Task.WhenAll(open);
                return;
            }
        }
    }

    private async Task CarryAsync(Socket connection, int port)
    {
        try
        {
            await using var stream = await _link.OpenStreamAsync(_stop.Token);
            var head = new byte[2];
            BinaryPrimitives.WriteUInt16BigEndian(head, (ushort)port);
            await stream.WriteAsync(head, _stop.Token);
            await Pump.RunAsync(connection, stream, _stop.Token);
        }
        catch (Exception fault) when (fault is IOException or SocketException or OperationCanceledException or ObjectDisposedException)
        {
            connection.Dispose();
        }
    }

    private void TakePackets(byte index, int port)
    {
        var socket = new Socket(AddressFamily.InterNetwork, SocketType.Dgram, ProtocolType.Udp);
        _open.Add(socket);
        if (OperatingSystem.IsWindows())
        {
            socket.ExclusiveAddressUse = true;
        }
        socket.Bind(new IPEndPoint(IPAddress.Loopback, port));
        var packets = _packets[index] = new PacketPort(index, socket);
        _running.Add(SendAsync(packets));
    }

    private async Task SendAsync(PacketPort port)
    {
        var buffer = new byte[2048];
        var anybody = new IPEndPoint(IPAddress.Any, 0);
        while (true)
        {
            try
            {
                var received = await port.Socket.ReceiveFromAsync(buffer, anybody, _stop.Token);
                if (received.ReceivedBytes <= PacketHead.LargestPacket)
                {
                    _link.TrySend([port.Index, port.FlowOf((IPEndPoint)received.RemoteEndPoint)], buffer.AsSpan(0, received.ReceivedBytes));
                }
            }
            catch (SocketException fault) when (fault.SocketErrorCode == SocketError.ConnectionReset)
            {
                // Windows tells here that the game has closed the port we last sent to
            }
            catch (SocketException) when (!_stop.IsCancellationRequested)
            {
                await Task.Delay(AfterFault);  // Such as a packet larger than any of the game's. The level goes on
            }
            catch (Exception fault) when (fault is SocketException or ObjectDisposedException or OperationCanceledException)
            {
                return;
            }
        }
    }

    /// <summary>Called by the connection, one packet at a time.</summary>
    private void Bring(ReadOnlySpan<byte> packet)
    {
        if (PacketHead.TryRead(packet, _packets.Length, out var head) && _packets[head.Port] is { } port && port.PlaceOf(head.Flow) is { } place)
        {
            try
            {
                port.Socket.SendTo(packet[PacketHead.Length..], place);
            }
            catch (Exception fault) when (fault is SocketException or ObjectDisposedException)
            {
                // The game has closed it
            }
        }
    }

    /// <summary>One of the server's ports for packets, on this computer, and the game's own ports that have sent something there.</summary>
    private sealed class PacketPort(byte index, Socket socket)
    {
        private readonly Dictionary<IPEndPoint, byte> _flows = [];
        private readonly IPEndPoint?[] _places = new IPEndPoint?[256];
        private byte _next;

        public byte Index { get; } = index;
        public Socket Socket { get; } = socket;

        /// <summary>Only for the one who reads the socket.</summary>
        public byte FlowOf(IPEndPoint place)
        {
            if (_flows.TryGetValue(place, out var flow))
            {
                return flow;
            }
            flow = _next++;
            if (Interlocked.Exchange(ref _places[flow], place) is { } old)
            {
                _flows.Remove(old);
            }
            _flows.Add(place, flow);
            return flow;
        }

        public IPEndPoint? PlaceOf(byte flow) => Volatile.Read(ref _places[flow]);
    }
}
