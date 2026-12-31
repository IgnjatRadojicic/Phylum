using System.Collections.Concurrent;
using System.Diagnostics;
using System.Globalization;
using System.Net;
using System.Net.Sockets;
using System.Security.Cryptography;
using System.Text;
using System.Threading.Channels;
using Microsoft.Extensions.Logging;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Fleets;

/// <summary>The door's end: a game server that runs in a fleet, as if it ran here.</summary>
internal sealed partial class FleetSession : IServerSession
{
    /// <summary>For one order. Letting go of a player takes the longest: the game server gets ten seconds for it.</summary>
    private static readonly TimeSpan Patience = TimeSpan.FromSeconds(15), PingTime = TimeSpan.FromSeconds(12), BringTime = TimeSpan.FromSeconds(5), StopTime = TimeSpan.FromSeconds(75);

    private readonly FleetWire _wire;
    private readonly ConcurrentDictionary<int, (TaskCompletionSource<FleetDone> Done, FleetAct Act, SaveKey? Whose)> _orders = [];
    private readonly ConcurrentDictionary<IPAddress, FleetLine> _lines = [];
    private readonly ConcurrentDictionary<string, TaskCompletionSource<Socket>> _connecting;
    private readonly CancellationTokenSource _stop = new();
    /// <summary>A disk that refuses may work again a moment later, such as when somebody makes room. At the end we wait so long for that.</summary>
    /// <summary>For what the host gives and takes. The player's launcher waits ten seconds for all of the sign-in, and the rest can come later.</summary>
    private static readonly TimeSpan BeforeSignIn = TimeSpan.FromSeconds(4);

    private static readonly TimeSpan NextTry = TimeSpan.FromSeconds(1), LastTries = TimeSpan.FromSeconds(30);

    private readonly SaveVault _vault;
    private readonly ILogger _logger;

    /// <summary>
    /// What the fleet brings back, and the word that it was all. One after the other, and apart from the game's packets: those must not wait
    /// for the disk. Not many at once, or a fleet could fill the memory.
    /// </summary>
    private readonly Channel<(FleetMessage Kind, byte[] Content)> _coming = Channel.CreateBounded<(FleetMessage, byte[])>(8);
    private readonly Task _reading;
    private int _lastId;
    private bool? _endedWell;
    private int _isDisposed;

    /// <param name="connecting">Guests' connections that a fleet is about to bring, by their token.</param>
    public FleetSession(FleetWire wire, string name, int place, ServerPorts ports, ConcurrentDictionary<string, TaskCompletionSource<Socket>> connecting, SaveVault vault, ServerRules rules, ILogger logger)
    {
        (Rules, _wire, Name, Place, Ports, _connecting, _vault, _logger) = (rules, wire, name, place, ports, connecting, vault, logger);
        _reading = ReadAsync();
    }

    public string Name { get; }

    public int Place { get; }

    /// <summary>What we told it to go by. How much somebody can win there depends on it.</summary>
    internal ServerRules Rules { get; }

    /// <summary>For lines in our log that the fleet can cause.</summary>
    internal Quota Quota { get; } = new();

    public ServerPorts Ports { get; }

    /// <summary>And everything that it brought back until then is stored.</summary>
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

    /// <exception cref="IOException">They cannot play there, and what they have is not in danger.</exception>
    public async Task AdmitAsync(Player player, SignInTicket ticket)
    {
        await _vault.LendAsync(player, this);
        using (var time = new CancellationTokenSource(BeforeSignIn))
        {
            await _vault.CarryOutAsync(player.Save, time.Token);  // Before they sign in, as the game asks for its heroes only then
        }
        if (!await DoAsync(new FleetOrder(0, FleetAct.Admit, Save: player.Save.Value, Name: player.Name.Value, Picture: player.Picture?.Number, Ticket: ticket.Value, ShowsNewItems: player.ShowsNewItems), Patience, CancellationToken.None))
        {
            throw new IOException($"The fleet \"{Name}\" did not let {player.Name} in.");
        }
    }

    public async Task MuteAsync(SaveKey save, TimeSpan? length) =>
        await DoAsync(new FleetOrder(0, FleetAct.Mute, Save: save.Value, Seconds: length?.TotalSeconds), Patience, CancellationToken.None);

    public async Task SayAsync(string text)
    {
        if (!await DoAsync(new FleetOrder(0, FleetAct.Say, Name: text), Patience, CancellationToken.None))
        {
            throw new IOException($"The fleet \"{Name}\" did not answer.");
        }
    }

    /// <returns>Null if the fleet did not answer, or what it brought could not be stored.</returns>
    public async Task<ChangeAnswer?> ChangeAsync(SaveKey save, AccountChange change, CancellationToken cancellation) =>
        await AskAsync(new FleetOrder(0, FleetAct.Change, Save: save.Value, Change: change), Patience, cancellation) is { IsDone: true } done ? done.Answer : null;

    /// <returns>Whether the game server let go of them. Then their progress is here, and no longer there.</returns>
    public async Task<bool> ReleaseAsync(SaveKey save, CancellationToken cancellation)
    {
        if (!await DoAsync(new FleetOrder(0, FleetAct.Release, Save: save.Value), Patience, cancellation))
        {
            return false;
        }
        if (_vault.End(save, this))
        {
            await DoAsync(new FleetOrder(0, FleetAct.Forget, Save: save.Value), Patience, cancellation);
        }
        return true;
    }

    internal void Give(SaveKey save, HeroLook look) => _wire.SendLook(save, look);

    internal void Give(SaveKey save, byte[]? content) => _wire.SendSave(save, content);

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
    private async Task<bool> DoAsync(FleetOrder order, TimeSpan patience, CancellationToken cancellation) => (await AskAsync(order, patience, cancellation))?.IsDone == true;

    /// <returns>Null if the fleet is gone, or takes too long.</returns>
    private async Task<FleetDone?> AskAsync(FleetOrder order, TimeSpan patience, CancellationToken cancellation)
    {
        var id = Interlocked.Increment(ref _lastId);
        var done = new TaskCompletionSource<FleetDone>(TaskCreationOptions.RunContinuationsAsynchronously);
        _orders[id] = (done, order.Act, SaveKey.TryCreate(order.Save, out var whose) ? whose : null);
        try
        {
            if (Ended.IsCompleted)
            {
                return null;
            }
            Tell(order with { Id = id });
            await Task.WhenAny(done.Task, Ended, Task.Delay(patience, cancellation));
            cancellation.ThrowIfCancellationRequested();
            return done.Task.IsCompletedSuccessfully ? done.Task.Result : null;  // The last answer and the end can come at the same moment
        }
        finally
        {
            _orders.TryRemove(id, out _);
        }
    }

    private async Task ReadAsync()
    {
        await Task.Yield();
        var storing = StoreAsync();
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
                        if (_orders.TryGetValue(done.Id, out var order) && order.Act is FleetAct.Release or FleetAct.Change or FleetAct.Stop)
                        {
                            await _coming.Writer.WriteAsync((kind, content), _stop.Token);  // Only true once what came before it is stored
                            break;
                        }
                        order.Done?.TrySetResult(done);
                        break;
                    case FleetMessage.Notice:
                        TakeNotice(Encoding.UTF8.GetString(content));
                        break;
                    case FleetMessage.Save or FleetMessage.Look:
                        await _coming.Writer.WriteAsync((kind, content), _stop.Token);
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
#pragma warning disable CA1031  // Whatever it was, what the fleet has brought still has to be stored, and the others go on
        catch (Exception fault)
        {
            LogNonsense(fault, Name);
        }
#pragma warning restore CA1031
        _coming.Writer.Complete();
        await storing;
        _vault.EndAll(this);
    }

    /// <summary>For the host's eyes. A fleet that was broken into could say anything, and as much as it likes.</summary>
    private void TakeNotice(string text)
    {
        const int longest = 200;
        if (Quota.TryTake())
        {
            LogNotice(Name, string.Concat(text.Where(letter => !char.IsControl(letter) && char.GetUnicodeCategory(letter) != UnicodeCategory.Format).Take(longest)));
        }
    }

    private async Task StoreAsync()
    {
        var looks = new Dictionary<SaveKey, List<HeroLook>>();
        var failing = new HashSet<SaveKey>();  // Told once, not each second
        var unsaved = new Dictionary<SaveKey, (byte[] Content, IReadOnlyList<HeroLook> Looks)>();
        var lastTry = Stopwatch.StartNew();
        while (await IsMoreAsync())
        {
            if (unsaved.Count > 0 && lastTry.Elapsed >= NextTry)  // Also while there is always something new to read
            {
                await StoreAllAsync();
                lastTry.Restart();
            }
            if (!_coming.Reader.TryRead(out var next))
            {
                continue;
            }
            var (kind, content) = next;
            try
            {
                switch (kind)
                {
                    case FleetMessage.Look:
                        var (whose, look) = FleetWire.ReadLook(content);
                        // For whoever does not play there, or too many, they are not even remembered
                        if (_vault.IsLent(whose, this) && (looks.TryGetValue(whose, out var others) || looks.TryAdd(whose, others = [])) && others!.Count < FleetWire.MostNewLooks)
                        {
                            others.Add(look);
                        }
                        break;
                    case FleetMessage.Save:
                        var (save, bytes) = FleetWire.ReadSave(content);
                        looks.Remove(save, out var theirs);
                        // The looks of one that could not be stored are not sent again
                        unsaved[save] = (bytes, [.. theirs ?? [], .. unsaved.TryGetValue(save, out var earlier) ? earlier.Looks.Take(FleetWire.MostNewLooks) : []]);
                        await StoreOneAsync(save);
                        break;
                    default:
                        var done = FleetWire.Read(content, FleetJson.Default.FleetDone);
                        if (_orders.TryGetValue(done.Id, out var order))
                        {
                            if (order.Act == FleetAct.Stop)
                            {
                                await StoreAllBeforeTheEndAsync();
                            }
                            // "Done" means here that it is on our disk. Else the fleet would delete the only copy
                            var isStored = order.Act == FleetAct.Stop ? unsaved.Count == 0 : order.Whose is null || !unsaved.ContainsKey(order.Whose);
                            order.Done.TrySetResult(done with { IsDone = done.IsDone && isStored });
                        }
                        break;
                }
            }
            catch (IOException fault)
            {
                if (Quota.TryTake())
                {
                    LogNonsense(fault, Name);
                }
            }
        }
        await StoreAllBeforeTheEndAsync();
        foreach (var save in unsaved.Keys)
        {
            LogLost(Name, save.Value);
        }

        // False once the fleet is gone. True without something to read if it is time to try again
        async Task<bool> IsMoreAsync()
        {
            var more = _coming.Reader.WaitToReadAsync().AsTask();
            return unsaved.Count > 0 && await Task.WhenAny(more, Task.Delay(TimeSpan.FromTicks(Math.Max(0, (NextTry - lastTry.Elapsed).Ticks)))) != more || await more;
        }

        async Task StoreAllAsync()
        {
            foreach (var save in unsaved.Keys.ToList())
            {
                await StoreOneAsync(save);
            }
        }

        async Task StoreAllBeforeTheEndAsync()
        {
            for (var waited = TimeSpan.Zero; unsaved.Count > 0 && waited < LastTries; waited += NextTry)
            {
                await StoreAllAsync();
                if (unsaved.Count > 0)
                {
                    await Task.Delay(NextTry);
                }
            }
        }

        async Task StoreOneAsync(SaveKey save)
        {
            var (bytes, theirs) = unsaved[save];
            try
            {
                await _vault.TakeBackAsync(save, this, bytes, theirs);
                unsaved.Remove(save);
                if (failing.Remove(save))
                {
                    LogStoredAfterAll(Name, save.Value);
                }
            }
#pragma warning disable CA1031  // Whatever is wrong with this one, the others' progress still has to be stored
            catch (Exception fault)
            {
                if (failing.Add(save))
                {
                    LogNotStored(fault, Name, save.Value);
                }
            }
#pragma warning restore CA1031
        }
    }

    [LoggerMessage(LogLevel.Warning, "In the fleet \"{Fleet}\": {Notice}")]
    private partial void LogNotice(string fleet, string notice);

    [LoggerMessage(LogLevel.Error, "The fleet \"{Fleet}\" makes no sense")]
    private partial void LogNonsense(Exception fault, string fleet);

    [LoggerMessage(LogLevel.Critical, "The progress {Save} from the fleet \"{Fleet}\" cannot be stored. It is tried again each second. Is the disk full?")]
    private partial void LogNotStored(Exception fault, string fleet, string save);

    [LoggerMessage(LogLevel.Warning, "The progress {Save} from the fleet \"{Fleet}\" is stored after all")]
    private partial void LogStoredAfterAll(string fleet, string save);

    [LoggerMessage(LogLevel.Critical, "The last progress {Save} from the fleet \"{Fleet}\" is lost: it could not be stored until the end")]
    private partial void LogLost(string fleet, string save);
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
