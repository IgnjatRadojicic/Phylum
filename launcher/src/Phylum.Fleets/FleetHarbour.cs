using System.Collections.Concurrent;
using System.Globalization;
using System.Net.Sockets;
using System.Runtime.Versioning;
using System.Threading.Channels;
using Microsoft.Extensions.Logging;
using Phylum.Launcher.Application.Common;
using Phylum.Launcher.Application.Playing;

[assembly: SupportedOSPlatform("linux")]

namespace Phylum.Fleets;

/// <summary>
/// Where fleets come in: for each a socket that is a file, in a folder of its own. A fleet is given only its own folder, so where it calls says
/// which one it is, and one that was broken into cannot pose as another to get its players. The door is an ordinary game server to those above,
/// only that it waits for a fleet in place of starting one.
/// </summary>
/// <param name="folder">The fleets' folders are in it, called 1, 2 and so on.</param>
internal sealed partial class FleetHarbour(string folder, FleetNames names, ServerSize size, FleetRules rules, SaveVault vault, ILogger<FleetHarbour> logger) : IGameServer, IAsyncDisposable
{
    private static readonly TimeSpan HelloTime = TimeSpan.FromSeconds(10), StartTime = TimeSpan.FromMinutes(2);

    /// <summary>What the last one of this place brought may still be on its way to the disk.</summary>
    private static readonly TimeSpan LastOneLeaves = TimeSpan.FromSeconds(40);

    /// <summary>So many callers at one place may still have to say what they want. A guest's connection needs only a moment.</summary>
    private const int MostGreeted = 32;

    private readonly ConcurrentDictionary<string, TaskCompletionSource<Socket>> _connecting = [];
    private readonly Channel<FleetSession> _ready = Channel.CreateUnbounded<FleetSession>();
    private readonly CancellationTokenSource _stop = new();
    private readonly List<Berth> _berths = [];
    private int _isDisposed;

    /// <summary>From here on fleets can come.</summary>
    public void Open()
    {
        for (var i = 0; i < FleetNames.Most; ++i)
        {
            var place = PlaceOf(folder, i);
            Directory.CreateDirectory(Path.GetDirectoryName(place)!);
            File.Delete(place);  // Left by one that was killed
            var berth = new Berth(i, place);
            _berths.Add(berth);
            berth.Socket.Bind(new UnixDomainSocketEndPoint(place));
            // Fleets run as another user, who has nothing in common with this one but the group
            File.SetUnixFileMode(place, UnixFileMode.UserRead | UnixFileMode.UserWrite | UnixFileMode.GroupRead | UnixFileMode.GroupWrite);
            berth.Socket.Listen();
            berth.Running = AcceptAsync(berth);
        }
    }

    internal static string PlaceOf(string folder, int number) => Path.Combine(folder, (number + 1).ToString(CultureInfo.InvariantCulture), "door.sock");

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
        foreach (var berth in _berths)
        {
            berth.Socket.Dispose();
            await berth.Running;
            File.Delete(berth.Place);
        }
        while (_ready.Reader.TryRead(out var fleet))
        {
            await fleet.DisposeAsync();
        }
        _stop.Dispose();
    }

    private async Task AcceptAsync(Berth berth)
    {
        var greeting = new List<Task>();
        while (true)
        {
            try
            {
                var caller = await berth.Socket.AcceptAsync(_stop.Token);
                greeting.RemoveAll(one => one.IsCompleted);
                if (greeting.Count >= MostGreeted)
                {
                    caller.Dispose();
                    continue;
                }
                greeting.Add(GreetAsync(berth, caller));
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

    private async Task GreetAsync(Berth berth, Socket caller)
    {
        FleetWire? wire = null;
        var (isTheirs, isKept) = (false, false);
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
                if (berth.Quota.TryTake())
                {
                    LogOtherVersion(names[berth.Number], hello.Version, FleetWire.Version);
                }
                return;
            }
            time.CancelAfter(LastOneLeaves + HelloTime);
            if (!await berth.Free.WaitAsync(LastOneLeaves, time.Token))
            {
                if (berth.Quota.TryTake())
                {
                    LogTwice(names[berth.Number]);
                }
                return;
            }
            isTheirs = true;
            var (name, theirs) = (names[berth.Number], rules[berth.Number]);
            wire.Send(FleetMessage.Start, new FleetStart(name, size.Guests, theirs), FleetJson.Default.FleetStart);
            time.CancelAfter(StartTime);
            var ready = await wire.ReceiveAsync(FleetMessage.Ready, FleetJson.Default.FleetReady, time.Token);
            var fleet = new FleetSession(wire, name, berth.Number, PortsOf(ready), _connecting, vault, theirs, logger);
            _ = fleet.Ended.ContinueWith(_ => berth.Free.Release(), TaskScheduler.Default);
            isKept = true;
            _ready.Writer.TryWrite(fleet);
            LogReady(name);
        }
        catch (Exception fault) when (fault is IOException or SocketException or OperationCanceledException or ObjectDisposedException)
        {
            if (berth.Quota.TryTake())
            {
                LogNotReady(names[berth.Number], fault.Message);
            }
        }
        finally
        {
            if (!isKept)
            {
                if (isTheirs)
                {
                    berth.Free.Release();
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

    [LoggerMessage(LogLevel.Warning, "The fleet \"{Name}\" did not get ready: {Reason}")]
    private partial void LogNotReady(string name, string reason);

    [LoggerMessage(LogLevel.Error, "The fleet \"{Name}\" came a second time while it is here, and was refused. It may be broken into: restart all with \"docker compose up -d --force-recreate\"")]
    private partial void LogTwice(string name);

    [LoggerMessage(LogLevel.Error, "The fleet \"{Name}\" has version {Theirs} and the door {Ours}. Update both")]
    private partial void LogOtherVersion(string name, int theirs, int ours);

    /// <summary>The place of one fleet.</summary>
    private sealed class Berth(int number, string place)
    {
        public int Number => number;

        public string Place => place;

        public Socket Socket { get; } = new(AddressFamily.Unix, SocketType.Stream, ProtocolType.Unspecified);

        public Task Running { get; set; } = Task.CompletedTask;

        /// <summary>Taken while its fleet is here.</summary>
        public SemaphoreSlim Free { get; } = new(1);

        public Quota Quota { get; } = new();
    }
}
