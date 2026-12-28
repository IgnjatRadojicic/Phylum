using System.Buffers.Binary;
using System.Net.Sockets;
using System.Threading.Channels;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Quic;

namespace Phylum.Launcher.Infrastructure.Friends;

/// <summary>
/// The host's end for one friend: takes their game's traffic out of the connection and gives it to the game server, and the other way round.
/// </summary>
internal sealed class HostRelay : IAsyncDisposable
{
    private readonly QuicLink _link;
    private readonly ServerPorts _ports;
    private readonly IGuestLine _line;
    private readonly int _packetPorts;
    private readonly CancellationTokenSource _stop = new();
    private readonly Task _running;
    private int _connections;
    private int _isDisposed;

    public HostRelay(QuicLink link, ServerPorts ports, IGuestLine line)
    {
        (_link, _ports, _line, _packetPorts) = (link, ports, line, PacketHead.PortsOf(ports).Count);
        line.Received = (port, flow, packet) => link.TrySend([port, flow], packet);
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
        await _line.DisposeAsync();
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
                var socket = await _line.ConnectAsync(port, _stop.Token);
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
        if (PacketHead.TryRead(packet, _packetPorts, out var head))
        {
            _line.Send(head.Port, head.Flow, packet[PacketHead.Length..]);
        }
    }
}
