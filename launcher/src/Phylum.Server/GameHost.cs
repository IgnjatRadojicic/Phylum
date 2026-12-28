using Microsoft.Extensions.Hosting;
using Microsoft.Extensions.Logging;
using Phylum.Launcher.Application.Friends;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Server;

/// <summary>Keeps the door open and looks after each game server behind it, until the program is asked to end. If one crashes, the others go on.</summary>
internal sealed partial class GameHost(IGameServer games, IFriendDoor doors, ServerIdentity identity, IEntry entry, OpenedDoor opened, Restarts restarts, Pulse pulse, CrashLogs crashes, TimeProvider clock,
    IHostApplicationLifetime life, ILogger<GameHost> logger) : BackgroundService
{
    protected override async Task ExecuteAsync(CancellationToken stop)
    {
        try
        {
            await HostAsync(stop);
        }
        catch (OperationCanceledException) when (stop.IsCancellationRequested)
        {
            // Asked to end
        }
        life.StopApplication();
    }

    private async Task HostAsync(CancellationToken stop)
    {
        var me = await identity.GetAsync(stop);
        var fleets = new RunningFleets();
        var room = new SemaphoreSlim(games.MostAtOnce);  // Not disposed of: it holds nothing of the system's
        var isOpen = new TaskCompletionSource<IOpenDoor>(TaskCreationOptions.RunContinuationsAsynchronously);
        var doorIsClosed = new TaskCompletionSource(TaskCreationOptions.RunContinuationsAsynchronously);
        var kept = new List<Task>();
        IOpenDoor? door = null;
        IDisposable? shown = null;
        try
        {
            while (true)
            {
                await room.WaitAsync(stop);
                var game = await StartGameAsync(stop);
                var fleet = fleets.Add(game.Name, game);
                kept.RemoveAll(one => one.IsCompletedSuccessfully);
                kept.Add(KeepAsync(fleets, fleet, isOpen.Task, room, doorIsClosed.Task, stop));
                if (door is null)
                {
                    var open = await doors.OpenAsync(me, fleets, entry, stop);
                    if (!open.IsSuccess)
                    {
                        LogNoDoor(open.Error.Value);
                        Environment.ExitCode = 1;
                        return;
                    }
                    door = open.Value;
                    shown = opened.Show(door);
                    LogOpen(door.Port, door.Router);
                    isOpen.SetResult(door);
                }
            }
        }
        finally
        {
            shown?.Dispose();
            if (door is not null)
            {
                await door.DisposeAsync();  // Sends everybody their progress, and only then do the game servers end
            }
            isOpen.TrySetCanceled(CancellationToken.None);
            doorIsClosed.SetResult();
            await Task.WhenAll(kept);
        }
    }

    /// <summary>One game server, until it is gone.</summary>
    private async Task KeepAsync(RunningFleets fleets, Fleet fleet, Task<IOpenDoor> opening, SemaphoreSlim room, Task doorIsClosed, CancellationToken stop)
    {
        var (game, isOver) = (fleet.Session, false);
        try
        {
            var door = await opening;
            if (await pulse.HangsAsync(game, stop))
            {
                LogHangs(fleet.Name);
                game.Kill();
                await game.Ended;
            }
            else
            {
                LogCrashed(fleet.Name);
            }
            KeepLog();
            fleets.Remove(fleet);
            await door.SendHomeAsync(game);  // As it was last saved. The rest is lost with the server
            await game.DisposeAsync();
            isOver = true;
            if (games.MostAtOnce == 1)  // Else it is not we who start them
            {
                await Task.Delay(restarts.NextWait(), clock, stop);
            }
            room.Release();
        }
        catch (OperationCanceledException) when (!isOver)
        {
            await doorIsClosed;
            if (!await game.StopAsync())
            {
                LogNotSaved(fleet.Name);
            }
            await game.DisposeAsync();
        }
        catch (OperationCanceledException)
        {
            // Asked to end while nothing ran
        }
    }

    private void KeepLog()
    {
        try
        {
            crashes.Keep();
        }
        catch (Exception fault) when (fault is IOException or UnauthorizedAccessException)
        {
            LogNotKept(fault);  // Such as a full disk. No reason to stay closed
        }
    }

    private async Task<IServerSession> StartGameAsync(CancellationToken stop)
    {
        while (true)
        {
            var start = await games.StartAsync(stop);
            if (start.IsSuccess)
            {
                restarts.Started();
                return start.Value;
            }
            var wait = restarts.NextWait();
            LogNoStart(start.Error.Value, wait);
            await Task.Delay(wait, clock, stop);
        }
    }

    [LoggerMessage(LogLevel.Information, "Open on UDP port {Port}. Its address: {Answer}")]
    private partial void LogOpen(int port, RouterAnswer answer);

    [LoggerMessage(LogLevel.Critical, "The door cannot be opened: {Error}")]
    private partial void LogNoDoor(HostError error);

    [LoggerMessage(LogLevel.Error, "The game server {Name} has crashed. Everybody there is sent home, and it starts again")]
    private partial void LogCrashed(string name);

    [LoggerMessage(LogLevel.Error, "The game server {Name} no longer answers. It is ended by force, everybody there is sent home, and it starts again")]
    private partial void LogHangs(string name);

    [LoggerMessage(LogLevel.Warning, "The log of the crash could not be kept")]
    private partial void LogNotKept(Exception fault);

    [LoggerMessage(LogLevel.Error, "The game server did not start: {Error}. Again in {Wait}")]
    private partial void LogNoStart(PlayError error, TimeSpan wait);

    [LoggerMessage(LogLevel.Error, "The game server {Name} did not end by itself. The last minutes of progress may be missing")]
    private partial void LogNotSaved(string name);
}

/// <summary>The door that is open right now, for whoever gives orders.</summary>
internal sealed class OpenedDoor
{
    private volatile IOpenDoor? _now;

    public IOpenDoor? Now => _now;

    public IDisposable Show(IOpenDoor door)
    {
        _now = door;
        return new Closing(this);
    }

    private sealed class Closing(OpenedDoor shown) : IDisposable
    {
        public void Dispose() => shown._now = null;
    }
}
