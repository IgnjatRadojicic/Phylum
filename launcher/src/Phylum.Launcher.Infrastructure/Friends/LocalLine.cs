using System.Net;
using System.Net.Sockets;
using Phylum.Launcher.Application.Playing;

namespace Phylum.Launcher.Infrastructure.Friends;

/// <summary>A guest's line to a game server on this very computer: plain sockets, from the guest's own local address.</summary>
internal sealed class LocalLine(ServerPorts ports, IPAddress from) : IGuestLine
{
    /// <summary>The game uses one for a level and few for other things. A friend's launcher cannot make us open more.</summary>
    private const int MostFlows = 8;

    private readonly IReadOnlyList<int> _packetPorts = PacketHead.PortsOf(ports);
    private readonly Dictionary<PacketHead, Flow> _flows = [];
    private bool _isDisposed;

    public PacketHandler? Received { get; set; }

    public async Task<Socket> ConnectAsync(int port, CancellationToken cancellation)
    {
        if (!ports.Connections.Contains(port))
        {
            throw new IOException("Not one of the server's: nothing else on this computer is the guest's business.");
        }
        var socket = new Socket(AddressFamily.InterNetwork, SocketType.Stream, ProtocolType.Tcp);
        try
        {
            socket.Bind(new IPEndPoint(from, 0));
            await socket.ConnectAsync(new IPEndPoint(IPAddress.Loopback, port), cancellation);
            return socket;
        }
        catch
        {
            socket.Dispose();
            throw;
        }
    }

    public void Send(byte port, byte flow, ReadOnlySpan<byte> packet)
    {
        if (port >= _packetPorts.Count)
        {
            return;
        }
        try
        {
            GetFlow(new PacketHead(port, flow)).Send(packet, SocketFlags.None, out _);
        }
        catch (Exception fault) when (fault is SocketException or ObjectDisposedException)
        {
            // A lost packet. The game sends it again
        }
    }

    public ValueTask DisposeAsync()
    {
        lock (_flows)
        {
            _isDisposed = true;
            foreach (var flow in _flows.Values)
            {
                flow.Dispose();
            }
            _flows.Clear();
        }
        return ValueTask.CompletedTask;
    }

    private Socket GetFlow(PacketHead head)
    {
        lock (_flows)
        {
            ObjectDisposedException.ThrowIf(_isDisposed, this);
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
            socket.Bind(new IPEndPoint(from, 0));
            socket.Connect(IPAddress.Loopback, _packetPorts[head.Port]);
            flow = new Flow(socket) { LastUsed = Environment.TickCount64 };
            _flows.Add(head, flow);
            _ = ReturnAsync(head, flow);
            return socket;
        }
    }

    private async Task ReturnAsync(PacketHead head, Flow flow)
    {
        var buffer = new byte[2048];
        while (true)
        {
            try
            {
                var length = await flow.Socket.ReceiveAsync(buffer);
                if (length <= PacketHead.LargestPacket)
                {
                    Received?.Invoke(head.Port, head.Flow, buffer.AsSpan(0, length));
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
