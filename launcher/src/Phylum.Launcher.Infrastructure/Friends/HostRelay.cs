using System.Buffers.Binary;
using System.Net;
using System.Net.Sockets;
using System.Threading.Channels;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Quic;

namespace Phylum.Launcher.Infrastructure.Friends;

/// <summary>
/// The host's end for one friend: takes their game's traffic out of the connection and gives it to the server. It comes to
/// the server from a local address that only this friend has. The server ties a level's traffic to the sign-in by that.
/// </summary>
internal sealed class HostRelay : IAsyncDisposable
{
    /// <summary>The game uses one for a level and few for other things. A friend's launcher cannot make us open more.</summary>
    private const int MostFlows = 8;

    private readonly QuicLink _link;
    private readonly ServerPorts _ports;
    private readonly int _levelPort;
    private readonly IPAddress _from;
    private readonly CancellationTokenSource _stop = new();
    private readonly Dictionary<PacketHead, Flow> _flows = [];
    private readonly Task _running;
    private int _connections;
    private int _isDisposed;

    public HostRelay(QuicLink link, ServerPorts ports, IPAddress from, int levelPort)
    {
        (_link, _ports, _from, _levelPort) = (link, ports, from, levelPort);
        link.DatagramReceived = Take;
        _running = AcceptAsync();
    }

    /// <summary>How many connections of the friend's game are open. None: the game is closed.</summary>
    public int Connections => Volatile.Read(ref _connections);

    public async ValueTask DisposeAsync()
    {
        if (Interlocked.Exchange(ref _isDisposed, 1) != 0)
        {
            return;
        }
        _link.DatagramReceived = null;
        await _stop.CancelAsync();
        await _running;
        lock (_flows)
        {
            foreach (var flow in _flows.Values)
            {
                flow.Dispose();
            }
            _flows.Clear();
        }
        _stop.Dispose();
    }

    private async Task AcceptAsync()
    {
        var open = new List<Task>();
        try
        {
            while (true)
            {
                var stream = await _link.AcceptStreamAsync(_stop.Token);
                open.RemoveAll(task => task.IsCompleted);
                open.Add(ConnectAsync(stream));
            }
        }
        catch (Exception fault) when (fault is OperationCanceledException or ChannelClosedException)
        {
            await Task.WhenAll(open);
        }
    }

    private async Task ConnectAsync(QuicByteStream stream)
    {
        await using (stream)
        {
            Interlocked.Increment(ref _connections);
            try
            {
                var head = new byte[2];
                await stream.ReadExactlyAsync(head, _stop.Token);
                var port = BinaryPrimitives.ReadUInt16BigEndian(head);
                if (!_ports.Connections.Contains(port))
                {
                    return;  // Not one of the server's: nothing else on this computer is the friend's business
                }
                var socket = new Socket(AddressFamily.InterNetwork, SocketType.Stream, ProtocolType.Tcp);
                try
                {
                    socket.Bind(new IPEndPoint(_from, 0));
                    await socket.ConnectAsync(new IPEndPoint(IPAddress.Loopback, port), _stop.Token);
                }
                catch
                {
                    socket.Dispose();
                    throw;
                }
                await Pump.RunAsync(socket, stream, _stop.Token);
            }
            catch (Exception fault) when (fault is IOException or SocketException or OperationCanceledException)
            {
                // Over. The friend's game notices by itself
            }
            finally
            {
                Interlocked.Decrement(ref _connections);
            }
        }
    }

    /// <summary>Called by the connection, one packet at a time.</summary>
    private void Take(ReadOnlySpan<byte> packet)
    {
        if (!PacketHead.TryRead(packet, out var head))
        {
            return;
        }
        try
        {
            GetFlow(head).Send(packet[PacketHead.Length..], SocketFlags.None, out _);
        }
        catch (Exception fault) when (fault is SocketException or ObjectDisposedException)
        {
            // A lost packet. The game sends it again
        }
    }

    private Socket GetFlow(PacketHead head)
    {
        lock (_flows)
        {
            ObjectDisposedException.ThrowIf(_stop.IsCancellationRequested, this);
            if (_flows.TryGetValue(head, out var flow))
            {
                flow.LastUsed = Environment.TickCount64;
                return flow.Socket;
            }
            if (_flows.Count >= MostFlows)
            {
                var oldest = _flows.MinBy(entry => entry.Value.LastUsed);
                oldest.Value.Dispose();
                _flows.Remove(oldest.Key);
            }
            var socket = new Socket(AddressFamily.InterNetwork, SocketType.Dgram, ProtocolType.Udp) { Blocking = false };
            socket.Bind(new IPEndPoint(_from, 0));
            socket.Connect(IPAddress.Loopback, head.Kind == PacketKind.Level ? _levelPort : _ports.Quality);
            flow = new Flow(socket) { LastUsed = Environment.TickCount64 };
            _flows.Add(head, flow);
            _ = ReturnAsync(head, flow);
            return socket;
        }
    }

    private async Task ReturnAsync(PacketHead head, Flow flow)
    {
        var buffer = new byte[2048];
        byte[] mark = [(byte)head.Kind, head.Flow];
        while (true)
        {
            try
            {
                var length = await flow.Socket.ReceiveAsync(buffer);
                if (length <= PacketHead.LargestPacket)
                {
                    _link.TrySend(mark, buffer.AsSpan(0, length));
                }
            }
            catch (SocketException fault) when (fault.SocketErrorCode is SocketError.ConnectionReset or SocketError.ConnectionRefused)
            {
                // No level is open there yet, or any more. One may be soon
            }
            catch (SocketException) when (!flow.IsOver)
            {
                await Task.Delay(20);  // Such as a packet larger than any of the game's. The level goes on
            }
            catch (Exception fault) when (fault is SocketException or ObjectDisposedException)
            {
                return;
            }
        }
    }

    private sealed class Flow(Socket socket) : IDisposable
    {
        private volatile bool _isOver;

        public Socket Socket { get; } = socket;
        public long LastUsed { get; set; }
        public bool IsOver => _isOver;

        public void Dispose()
        {
            _isOver = true;
            Socket.Dispose();
        }
    }
}
