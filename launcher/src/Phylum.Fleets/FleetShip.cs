using System.Collections.Concurrent;
using System.Net;
using System.Net.Sockets;
using Microsoft.Extensions.Logging;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Launcher.Infrastructure.Profiles;

namespace Phylum.Fleets;

/// <param name="Saves">Where the game server has its accounts.</param>
internal sealed record FleetGame(IServerSession Session, ISaveStore Saves, LeftoverPictures Pictures);

/// <summary>The fleet's end: runs one game server and does what the door says. When either is gone, it ends, and is to be started again from outside.</summary>
internal sealed partial class FleetShip(string place, Func<ServerSize, ServerRules, CancellationToken, Task<FleetGame?>> start, ILogger logger)
{
    private static readonly TimeSpan NextTry = TimeSpan.FromSeconds(2);

    /// <summary>Where the game server writes what the host should know (<see cref="NoticeReader"/>). Null: nobody looks into it.</summary>
    public string? Notices { get; init; }

    /// <summary>Told when the game server has crashed, before the fleet ends and its files are gone.</summary>
    public Action? Crashed { get; init; }

    private const int MostNotices = 5;

    private readonly ConcurrentDictionary<IPAddress, IGuestLine> _lines = [];

    /// <summary>How often the door gets what is new. Tests do not wait so long.</summary>
    public TimeSpan NewsEvery { get; init; } = FleetShelf.Usual;

    /// <returns>Whether everything was saved, because the door or <paramref name="stop"/> asked for the end.</returns>
    public async Task<bool> RunAsync(CancellationToken stop)
    {
        await using var wire = new FleetWire(await ReachDoorAsync(FleetWire.Talk, stop));
        wire.Send(FleetMessage.Hello, new FleetHello(FleetWire.Version), FleetJson.Default.FleetHello);
        var how = await wire.ReceiveAsync(FleetMessage.Start, FleetJson.Default.FleetStart, stop);
        if (how.Guests is < 1 or > ServerSize.Most || await start(new ServerSize(how.Guests), how.Rules, stop) is not var (game, saves, pictures))
        {
            LogNoGame();
            return false;
        }
        var isSaved = false;
        using var shelf = new FleetShelf(saves, pictures, wire, NewsEvery, logger);
        using var watch = new CancellationTokenSource();
        var watching = Task.WhenAll(shelf.WatchAsync(watch.Token), PassNoticesOnAsync(wire, watch.Token));
        try
        {
            var ports = game.Ports;
            wire.Send(FleetMessage.Ready, new FleetReady(ports.Web, ports.Redirector, ports.Quality, ports.Connections, ports.Levels), FleetJson.Default.FleetReady);
            LogReady(how.Name);
            using var over = CancellationTokenSource.CreateLinkedTokenSource(stop);
            var obeying = ObeyAsync(wire, game, shelf, over.Token);
            if (await Task.WhenAny(obeying, game.Ended) == game.Ended)
            {
                LogCrashed();
                Crashed?.Invoke();
            }
            await over.CancelAsync();
            if (await obeying is { } last)
            {
                isSaved = await game.StopAsync();
                await shelf.BringAllBackAsync();
                wire.Send(FleetMessage.Done, new FleetDone(last.Id, isSaved), FleetJson.Default.FleetDone);
            }
        }
        finally
        {
            foreach (var line in _lines.Values)
            {
                await line.DisposeAsync();
            }
            isSaved = await game.StopAsync();
            await watch.CancelAsync();
            await watching;
            await shelf.BringAllBackAsync();  // After a crash as well: as they were last saved. If the door is gone, nobody hears it
            await game.DisposeAsync();
        }
        return isSaved;
    }

    private async Task PassNoticesOnAsync(FleetWire wire, CancellationToken stop)
    {
        if (Notices is null)
        {
            return;
        }
        var reader = new NoticeReader(Notices);
        using var timer = new PeriodicTimer(NewsEvery / 4);
        try
        {
            while (await timer.WaitForNextTickAsync(stop))
            {
                try
                {
                    foreach (var notice in reader.Read().TakeLast(MostNotices))
                    {
                        wire.SendNotice(notice);
                    }
                }
                catch (Exception fault) when (fault is IOException or UnauthorizedAccessException)
                {
                    LogUnread(fault);
                }
            }
        }
        catch (OperationCanceledException)
        {
            // The fleet ends
        }
    }

    /// <returns>The order to stop, or null if the door is gone.</returns>
    private async Task<FleetOrder?> ObeyAsync(FleetWire wire, IServerSession game, FleetShelf shelf, CancellationToken stop)
    {
        var doing = new List<Task>();
        using var over = CancellationTokenSource.CreateLinkedTokenSource(stop);
        try
        {
            while (true)
            {
                var (kind, content) = await wire.ReceiveAsync(stop);
                if (kind == FleetMessage.Packet)
                {
                    if (FleetWire.TryReadPacket(content, out var guest, out var port, out var flow, out var packet) && _lines.TryGetValue(guest, out var line))
                    {
                        line.Send(port, flow, packet);
                    }
                    continue;
                }
                if (kind is FleetMessage.Save or FleetMessage.Look)
                {
                    shelf.Take(kind, content);
                    continue;
                }
                var order = kind == FleetMessage.Order ? FleetWire.Read(content, FleetJson.Default.FleetOrder) : throw new IOException($"The door sent {kind}.");
                switch (order.Act)
                {
                    case FleetAct.Stop:
                        return order;
                    case FleetAct.OpenLine:  // These two in order, before the next message is read
                        OpenLine(wire, game, GuestOf(order));
                        break;
                    case FleetAct.CloseLine:
                        if (_lines.TryRemove(GuestOf(order), out var closing))
                        {
                            await closing.DisposeAsync();
                        }
                        break;
                    default:
                        doing.RemoveAll(one => one.IsCompleted);
                        doing.Add(DoAsync(wire, game, shelf, shelf.Arrived, order, over.Token));  // Some take seconds, and nobody else should wait for them
                        break;
                }
            }
        }
        catch (Exception fault) when (fault is IOException or SocketException or OperationCanceledException or ObjectDisposedException)
        {
            if (!stop.IsCancellationRequested)  // Else it is this fleet that ends
            {
                LogNoDoor(fault.Message);
            }
            return null;
        }
        finally
        {
            await over.CancelAsync();
            await Task.WhenAll(doing);
        }
    }

    private void OpenLine(FleetWire wire, IServerSession game, IPAddress guest)
    {
        var line = game.OpenLine(guest);
        line.Received = (port, flow, packet) => wire.SendPacket(guest, port, flow, packet);
        _lines[guest] = line;
    }

    /// <param name="arrived">What the door sent before this order lies here.</param>
    private async Task DoAsync(FleetWire wire, IServerSession game, FleetShelf shelf, Task arrived, FleetOrder order, CancellationToken stop)
    {
        var isDone = false;
        ChangeAnswer? answer = null;
        try
        {
            switch (order.Act)
            {
                case FleetAct.Ping:
                    isDone = await game.AnswersAsync(stop);
                    break;
                case FleetAct.Admit when SaveOf(order) is { } save && ProfileName.TryCreate(order.Name, out var player) && SignInTicket.TryRead(order.Ticket ?? "", out var ticket):
                    await arrived;
                    if (!shelf.Has(save))
                    {
                        break;  // They would begin anew
                    }
                    await game.AdmitAsync(new Player(save, player, ProfilePicture.TryCreate(order.Picture, out var picture) ? picture : null, order.ShowsNewItems), ticket);
                    isDone = true;
                    break;
                case FleetAct.Mute when SaveOf(order) is { } save:
                    await game.MuteAsync(save, order.Seconds is { } seconds ? TimeSpan.FromSeconds(seconds) : null);
                    isDone = true;
                    break;
                case FleetAct.Say when order.Name is { } text:
                    await game.SayAsync(text);
                    isDone = true;
                    break;
                case FleetAct.Change when SaveOf(order) is { } save && order.Change is { } change:
                    await arrived;
                    if (shelf.Has(save) && (answer = await game.ChangeAsync(save, change, stop)) is not null)
                    {
                        await shelf.BringBackAsync(save);
                        isDone = true;
                    }
                    break;
                case FleetAct.Release when SaveOf(order) is { } save:
                    isDone = await game.ReleaseAsync(save, stop);
                    await shelf.BringBackAsync(save);
                    break;
                case FleetAct.Forget when SaveOf(order) is { } save:
                    await shelf.ForgetAsync(save);
                    isDone = true;
                    break;
                case FleetAct.Connect when order.Token is { Length: FleetWire.TokenLength } token && _lines.TryGetValue(GuestOf(order), out var line):
                    var socket = await line.ConnectAsync(order.Port, stop);
                    _ = CarryAsync(socket, await BringAsync(socket, token, stop), stop);
                    isDone = true;
                    break;
            }
        }
#pragma warning disable CA1031  // One order must never take the fleet and everybody in it with it
        catch (Exception fault)
        {
            LogFailed(order.Act, fault.Message);
        }
#pragma warning restore CA1031
        wire.Send(FleetMessage.Done, new FleetDone(order.Id, isDone, answer), FleetJson.Default.FleetDone);
    }

    private async Task<Socket> BringAsync(Socket game, byte[] token, CancellationToken stop)
    {
        try
        {
            var door = await ReachDoorAsync(FleetWire.GuestConnection, stop);
            await door.SendAsync(token, stop);
            return door;
        }
        catch
        {
            game.Dispose();
            throw;
        }
    }

    private static async Task CarryAsync(Socket game, Socket door, CancellationToken stop)
    {
        try
        {
            game.NoDelay = true;
            await SocketPump.RunAsync(game, door, stop);
        }
        catch (Exception fault) when (fault is IOException or SocketException or ObjectDisposedException)
        {
            // Over. The guest's game notices by itself
        }
    }

    /// <summary>At the start the door may not be there yet.</summary>
    private async Task<Socket> ReachDoorAsync(byte kind, CancellationToken stop)
    {
        for (var isFirst = true; ; isFirst = false)
        {
            var socket = new Socket(AddressFamily.Unix, SocketType.Stream, ProtocolType.Unspecified);
            try
            {
                await socket.ConnectAsync(new UnixDomainSocketEndPoint(place), stop);
                await socket.SendAsync(new[] { kind }, stop);
                return socket;
            }
            catch (SocketException fault) when (kind == FleetWire.Talk)
            {
                socket.Dispose();
                if (isFirst)
                {
                    LogWaiting(place, fault.Message);
                }
                await Task.Delay(NextTry, stop);
            }
            catch
            {
                socket.Dispose();
                throw;
            }
        }
    }

    private static SaveKey? SaveOf(FleetOrder order) => SaveKey.TryCreate(order.Save, out var save) ? save : null;

    /// <summary>Never 127.0.0.1: from there the game server takes orders that no guest may give.</summary>
    private static IPAddress GuestOf(FleetOrder order) => IPAddress.TryParse(order.Guest, out var guest) && IPAddress.IsLoopback(guest) && !guest.Equals(IPAddress.Loopback)
        ? guest : throw new IOException("An address that no guest can have.");

    [LoggerMessage(LogLevel.Information, "Waiting for the door at {Place}: {Reason}")]
    private partial void LogWaiting(string place, string reason);

    [LoggerMessage(LogLevel.Information, "\"{Name}\" is ready")]
    private partial void LogReady(string name);

    [LoggerMessage(LogLevel.Critical, "The game server did not start")]
    private partial void LogNoGame();

    [LoggerMessage(LogLevel.Warning, "What the game server tells the host cannot be read")]
    private partial void LogUnread(Exception fault);

    [LoggerMessage(LogLevel.Error, "The game server has crashed")]
    private partial void LogCrashed();

    [LoggerMessage(LogLevel.Warning, "The door is gone: {Reason}")]
    private partial void LogNoDoor(string reason);

    [LoggerMessage(LogLevel.Warning, "The order {Act} failed: {Reason}")]
    private partial void LogFailed(FleetAct act, string reason);
}
