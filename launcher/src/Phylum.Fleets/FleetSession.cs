using System.Collections.Concurrent;
using System.Net;
using System.Net.Sockets;
using System.Security.Cryptography;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Fleets;

/// <summary>The door's end: a game server that runs in a fleet, as if it ran here.</summary>
internal sealed class FleetSession : IServerSession
{
    /// <summary>For one order. Letting go of a player takes the longest: the game server gets ten seconds for it.</summary>
    private static readonly TimeSpan Patience = TimeSpan.FromSeconds(15), PingTime = TimeSpan.FromSeconds(12), BringTime = TimeSpan.FromSeconds(5), StopTime = TimeSpan.FromSeconds(75);

    private readonly FleetWire _wire;
    private readonly ConcurrentDictionary<int, TaskCompletionSource<bool>> _orders = [];
    private readonly ConcurrentDictionary<IPAddress, FleetLine> _lines = [];
    private readonly ConcurrentDictionary<string, TaskCompletionSource<Socket>> _connecting;
    private readonly CancellationTokenSource _stop = new();
    private readonly Task _reading;
    private int _lastId;
    private bool? _endedWell;
    private int _isDisposed;

    /// <param name="connecting">Guests' connections that a fleet is about to bring, by their token.</param>
    public FleetSession(FleetWire wire, string name, ServerPorts ports, ConcurrentDictionary<string, TaskCompletionSource<Socket>> connecting)
    {
        (_wire, Name, Ports, _connecting) = (wire, name, ports, connecting);
        _reading = ReadAsync();
    }

    public string Name { get; }

    public ServerPorts Ports { get; }

    public Task Ended => _reading;

    public Task<bool> AnswersAsync(CancellationToken cancellation) => DoAsync(new FleetOrder(0, FleetAct.Ping), PingTime, cancellation);

    /// <summary>It ends by itself once it has lost the door, and whoever runs the containers starts it again.</summary>
    public void Kill() => _stop.Cancel();

    public IGuestLine OpenLine(IPAddress from)
    {
        var line = new FleetLine(this, from);
        _lines[from] = line;
        Tell(new FleetOrder(0, FleetAct.OpenLine, Guest: from.ToString()));
        return line;
    }

    public async Task AdmitAsync(Player player, SignInTicket ticket) =>
        await DoAsync(new FleetOrder(0, FleetAct.Admit, Save: player.Save.Value, Name: player.Name.Value, Picture: player.Picture?.Number, Ticket: ticket.Value), Patience, CancellationToken.None);

    public async Task MuteAsync(SaveKey save, TimeSpan? length) =>
        await DoAsync(new FleetOrder(0, FleetAct.Mute, Save: save.Value, Seconds: length?.TotalSeconds), Patience, CancellationToken.None);

    public Task<bool> ReleaseAsync(SaveKey save, CancellationToken cancellation) => DoAsync(new FleetOrder(0, FleetAct.Release, Save: save.Value), Patience, cancellation);

    public async Task<bool> StopAsync() => _endedWell ??= await DoAsync(new FleetOrder(0, FleetAct.Stop), StopTime, CancellationToken.None);

    public async ValueTask DisposeAsync()
    {
        if (Interlocked.Exchange(ref _isDisposed, 1) != 0)
        {
            return;
        }
        await StopAsync();
        await _stop.CancelAsync();
        await _reading;
        await _wire.DisposeAsync();
        _stop.Dispose();
    }

    internal void Forget(FleetLine line, IPAddress from)
    {
        if (_lines.TryRemove(new KeyValuePair<IPAddress, FleetLine>(from, line)))
        {
            Tell(new FleetOrder(0, FleetAct.CloseLine, Guest: from.ToString()));
        }
    }

    internal void SendPacket(IPAddress guest, byte port, byte flow, ReadOnlySpan<byte> packet) => _wire.SendPacket(guest, port, flow, packet);

    internal async Task<Socket> ConnectAsync(IPAddress guest, int port, CancellationToken cancellation)
    {
        var token = RandomNumberGenerator.GetBytes(FleetWire.TokenLength);
        var key = Convert.ToHexString(token);
        var coming = new TaskCompletionSource<Socket>(TaskCreationOptions.RunContinuationsAsynchronously);
        _connecting[key] = coming;
        var isTaken = false;
        try
        {
            if (!await DoAsync(new FleetOrder(0, FleetAct.Connect, Guest: guest.ToString(), Port: port, Token: token), Patience, cancellation))
            {
                throw new IOException("The fleet's game server does not take the connection.");
            }
            // It has brought the connection before it said so, but that came another way and may still be read
            var socket = await coming.Task.WaitAsync(BringTime, cancellation);
            isTaken = true;
            return socket;
        }
        catch (TimeoutException fault)
        {
            throw new IOException("The fleet did not bring the connection.", fault);
        }
        finally
        {
            // One that comes too late finds nobody. One that comes this very moment is closed here
            _connecting.TryRemove(key, out _);
            if (!isTaken && !coming.TrySetCanceled(CancellationToken.None))
            {
                (await coming.Task).Dispose();
            }
        }
    }

    private void Tell(FleetOrder order) => _wire.Send(FleetMessage.Order, order, FleetJson.Default.FleetOrder);

    /// <returns>Whether the fleet has done it. False if it could not, is gone, or takes too long.</returns>
    private async Task<bool> DoAsync(FleetOrder order, TimeSpan patience, CancellationToken cancellation)
    {
        var id = Interlocked.Increment(ref _lastId);
        var done = new TaskCompletionSource<bool>(TaskCreationOptions.RunContinuationsAsynchronously);
        _orders[id] = done;
        try
        {
            if (Ended.IsCompleted)
            {
                return false;
            }
            Tell(order with { Id = id });
            await Task.WhenAny(done.Task, Ended, Task.Delay(patience, cancellation));
            cancellation.ThrowIfCancellationRequested();
            return done.Task.IsCompletedSuccessfully && done.Task.Result;  // The last answer and the end can come at the same moment
        }
        finally
        {
            _orders.TryRemove(id, out _);
        }
    }

    private async Task ReadAsync()
    {
        await Task.Yield();
        try
        {
            while (true)
            {
                var (kind, content) = await _wire.ReceiveAsync(_stop.Token);
                switch (kind)
                {
                    case FleetMessage.Packet:
                        if (FleetWire.TryReadPacket(content, out var guest, out var port, out var flow, out var packet) && _lines.TryGetValue(guest, out var line))
                        {
                            line.Received?.Invoke(port, flow, packet);
                        }
                        break;
                    case FleetMessage.Done:
                        var done = FleetWire.Read(content, FleetJson.Default.FleetDone);
                        if (_orders.TryGetValue(done.Id, out var order))
                        {
                            order.TrySetResult(done.IsDone);
                        }
                        break;
                    default:
                        throw new IOException($"The fleet sent {kind} at the wrong time.");
                }
            }
        }
        catch (Exception fault) when (fault is IOException or SocketException or OperationCanceledException or ObjectDisposedException)
        {
            // Over. Ended says so
        }
    }
}

/// <summary>A guest's line to a game server in a fleet.</summary>
internal sealed class FleetLine(FleetSession fleet, IPAddress from) : IGuestLine
{
    public PacketHandler? Received { get; set; }

    public Task<Socket> ConnectAsync(int port, CancellationToken cancellation) => fleet.ConnectAsync(from, port, cancellation);

    public void Send(byte port, byte flow, ReadOnlySpan<byte> packet) => fleet.SendPacket(from, port, flow, packet);

    public ValueTask DisposeAsync()
    {
        fleet.Forget(this, from);
        return ValueTask.CompletedTask;
    }
}
