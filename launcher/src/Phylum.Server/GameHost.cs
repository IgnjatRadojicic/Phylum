using Microsoft.Extensions.Hosting;
using Microsoft.Extensions.Logging;
using Phylum.Launcher.Application.Friends;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Server;

/// <summary>Keeps the door open and looks after each fleet behind it, until the program is asked to end. If one crashes, the others go on.</summary>
/// <param name="games">Hands out each fleet that comes, and waits for the next.</param>
internal sealed partial class GameHost(IGameServer games, IFriendDoor doors, ServerIdentity identity, IEntry entry, OpenedDoor opened, Pulse pulse,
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
        var isOpen = new TaskCompletionSource<IOpenDoor>(TaskCreationOptions.RunContinuationsAsynchronously);
        var doorIsClosed = new TaskCompletionSource(TaskCreationOptions.RunContinuationsAsynchronously);
        var kept = new List<Task>();
        IOpenDoor? door = null;
        IDisposable? shown = null;
        try
        {
            while (true)
            {
                var start = await games.StartAsync(stop);
                if (!start.IsSuccess)
                {
                    throw new InvalidOperationException($"No fleet can come: {start.Error}.");  // Then nobody can play, and whoever runs the container starts it again
                }
                var game = start.Value;
                var fleet = fleets.Add(game.Name, game);
                kept.RemoveAll(one => one.IsCompletedSuccessfully);
                kept.Add(KeepAsync(fleets, fleet, isOpen.Task, doorIsClosed.Task, stop));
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
    private async Task KeepAsync(RunningFleets fleets, Fleet fleet, Task<IOpenDoor> opening, Task doorIsClosed, CancellationToken stop)
    {
        var game = fleet.Session;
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
            fleets.Remove(fleet);
            await door.SendHomeAsync(game);  // As it was last saved. The rest is lost with the server
            await game.DisposeAsync();
        }
        catch (OperationCanceledException)
        {
            await doorIsClosed;
            if (!await game.StopAsync())
            {
                LogNotSaved(fleet.Name);
            }
            await game.DisposeAsync();
        }
    }

    [LoggerMessage(LogLevel.Information, "Open on UDP port {Port}. Its address: {Answer}")]
    private partial void LogOpen(int port, RouterAnswer answer);

    [LoggerMessage(LogLevel.Critical, "The door cannot be opened: {Error}")]
    private partial void LogNoDoor(HostError error);

    [LoggerMessage(LogLevel.Error, "The fleet {Name} is gone. Everybody there is sent home. Its container starts it again")]
    private partial void LogCrashed(string name);

    [LoggerMessage(LogLevel.Error, "The fleet {Name} no longer answers. It is ended by force, and everybody there is sent home. Its container starts it again")]
    private partial void LogHangs(string name);

    [LoggerMessage(LogLevel.Error, "The fleet {Name} did not end by itself. The last minutes of progress may be missing")]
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
