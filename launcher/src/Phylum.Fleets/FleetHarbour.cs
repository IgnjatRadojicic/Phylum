using System.Collections.Concurrent;
using System.Net.Sockets;
using System.Runtime.Versioning;
using System.Threading.Channels;
using Microsoft.Extensions.Logging;
using Phylum.Launcher.Application.Common;
using Phylum.Launcher.Application.Playing;

[assembly: SupportedOSPlatform("linux")]

namespace Phylum.Fleets;

/// <summary>Where fleets come in: a socket that is a file. The door is an ordinary game server to those above, only that it waits for a fleet in place of starting one.</summary>
internal sealed partial class FleetHarbour(string place, FleetNames names, ServerSize size, ServerRules rules, SaveVault vault, ILogger<FleetHarbour> logger) : IGameServer, IAsyncDisposable
{
    private static readonly TimeSpan HelloTime = TimeSpan.FromSeconds(10), StartTime = TimeSpan.FromMinutes(2);

    private readonly ConcurrentDictionary<string, TaskCompletionSource<Socket>> _connecting = [];
    private readonly Channel<FleetSession> _ready = Channel.CreateUnbounded<FleetSession>();
    private readonly CancellationTokenSource _stop = new();
    private Task _running = Task.CompletedTask;
    private Socket? _socket;
    private int _isDisposed;

    /// <summary>From here on fleets can come.</summary>
    public void Open()
    {
        File.Delete(place);  // Left by one that was killed
        _socket = new Socket(AddressFamily.Unix, SocketType.Stream, ProtocolType.Unspecified);
        _socket.Bind(new UnixDomainSocketEndPoint(place));
        // Fleets run as another user, who has nothing in common with this one but the group
        File.SetUnixFileMode(place, UnixFileMode.UserRead | UnixFileMode.UserWrite | UnixFileMode.GroupRead | UnixFileMode.GroupWrite);
        _socket.Listen();
        _running = AcceptAsync(_socket);
    }

    /// <summary>The next fleet that is ready to play. Waits as long as it takes.</summary>
    public async Task<Result<IServerSession, PlayError>> StartAsync(CancellationToken cancellation)
    {
        while (true)
        {
            var fleet = await _ready.Reader.ReadAsync(cancellation);
            if (!fleet.Ended.IsCompleted)
            {
                return fleet;
            }
            await fleet.DisposeAsync();
        }
    }

    public async ValueTask DisposeAsync()
    {
        if (Interlocked.Exchange(ref _isDisposed, 1) != 0)
        {
            return;
        }
        await _stop.CancelAsync();
        _socket?.Dispose();
        await _running;
        while (_ready.Reader.TryRead(out var fleet))
        {
            await fleet.DisposeAsync();
        }
        File.Delete(place);
        _stop.Dispose();
    }

    private async Task AcceptAsync(Socket socket)
    {
        var greeting = new List<Task>();
        while (true)
        {
            try
            {
                var caller = await socket.AcceptAsync(_stop.Token);
                greeting.RemoveAll(one => one.IsCompleted);
                greeting.Add(GreetAsync(caller));
            }
            catch (SocketException) when (!_stop.IsCancellationRequested)
            {
                await Task.Delay(100);  // Such as too many open files. It may pass
            }
            catch (Exception fault) when (fault is SocketException or OperationCanceledException or ObjectDisposedException)
            {
                await Task.WhenAll(greeting);
                return;
            }
        }
    }

    private async Task GreetAsync(Socket caller)
    {
        FleetWire? wire = null;
        string? name = null;
        var isKept = false;
        try
        {
            using var time = CancellationTokenSource.CreateLinkedTokenSource(_stop.Token);
            time.CancelAfter(HelloTime);
            var kind = new byte[1];
            if (await caller.ReceiveAsync(kind, time.Token) != 1)
            {
                return;
            }
            if (kind[0] == FleetWire.GuestConnection)
            {
                isKept = await TakeConnectionAsync(caller, time.Token);
                return;
            }
            if (kind[0] != FleetWire.Talk)
            {
                return;
            }
            wire = new FleetWire(caller);
            var hello = await wire.ReceiveAsync(FleetMessage.Hello, FleetJson.Default.FleetHello, time.Token);
            if (hello.Version != FleetWire.Version)
            {
                LogOtherVersion(hello.Version, FleetWire.Version);
                return;
            }
            if (names.Take() is not var (free, place))
            {
                LogTooMany();
                return;
            }
            name = free;
            wire.Send(FleetMessage.Start, new FleetStart(name, size.Guests, rules), FleetJson.Default.FleetStart);
            time.CancelAfter(StartTime);
            var ready = await wire.ReceiveAsync(FleetMessage.Ready, FleetJson.Default.FleetReady, time.Token);
            var fleet = new FleetSession(wire, name, place, PortsOf(ready), _connecting, vault, logger);
            _ = fleet.Ended.ContinueWith(_ => names.Return(fleet.Name), TaskScheduler.Default);
            isKept = true;
            _ready.Writer.TryWrite(fleet);
            LogReady(name);
        }
        catch (Exception fault) when (fault is IOException or SocketException or OperationCanceledException or ObjectDisposedException)
        {
            LogNotReady(fault.Message);
        }
        finally
        {
            if (!isKept)
            {
                if (name is not null)
                {
                    names.Return(name);
                }
                if (wire is not null)
                {
                    await wire.DisposeAsync();
                }
                caller.Dispose();
            }
        }
    }

    private async Task<bool> TakeConnectionAsync(Socket caller, CancellationToken cancellation)
    {
        var token = new byte[FleetWire.TokenLength];
        for (var length = 0; length < token.Length;)
        {
            var more = await caller.ReceiveAsync(token.AsMemory(length), cancellation);
            if (more == 0)
            {
                return false;
            }
            length += more;
        }
        return _connecting.TryRemove(Convert.ToHexString(token), out var expected) && expected.TrySetResult(caller);
    }

    /// <summary>The fleet names them, and guests' launchers open the same ones on their own computers. They check that these are none of the system's.</summary>
    private static ServerPorts PortsOf(FleetReady ready)
    {
        const int most = 16;
        return ready.Connections is { Count: > 0 and <= most } connections && ready.Levels is { Count: > 0 and <= ServerSize.Most + 1 } levels
            && connections.Concat(levels).Append(ready.Web).Append(ready.Redirector).Append(ready.Quality).All(port => port is > 0 and <= ushort.MaxValue)
            ? new ServerPorts(ready.Web, ready.Redirector) { Quality = ready.Quality, Connections = connections, Levels = levels }
            : throw new IOException("The fleet's ports cannot be right.");
    }

    [LoggerMessage(LogLevel.Information, "The fleet \"{Name}\" is ready")]
    private partial void LogReady(string name);

    [LoggerMessage(LogLevel.Warning, "A fleet did not get ready: {Reason}")]
    private partial void LogNotReady(string reason);

    [LoggerMessage(LogLevel.Error, "One more fleet came than there should be, and was refused. If you have not just changed their number, one may be broken into: restart all with \"docker compose up -d --force-recreate\"")]
    private partial void LogTooMany();

    [LoggerMessage(LogLevel.Error, "A fleet has version {Theirs} and the door {Ours}. Update both")]
    private partial void LogOtherVersion(int theirs, int ours);
}
