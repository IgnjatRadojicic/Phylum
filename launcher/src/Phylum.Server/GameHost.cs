using Microsoft.Extensions.Hosting;
using Microsoft.Extensions.Logging;
using Phylum.Launcher.Application.Friends;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Server;

/// <summary>Keeps the game server running and the door to it open, until the program is asked to end.</summary>
internal sealed partial class GameHost(IGameServer games, IFriendDoor doors, ServerIdentity identity, OpenedDoor opened, Restarts restarts, Pulse pulse, CrashLogs crashes, TimeProvider clock,
    IHostApplicationLifetime life, ILogger<GameHost> logger) : BackgroundService
{
    protected override async Task ExecuteAsync(CancellationToken stop)
    {
        try
        {
            while (!await HostAsync(stop))
            {
                // Begins anew, door and all
            }
        }
        catch (OperationCanceledException) when (stop.IsCancellationRequested)
        {
            // Asked to end before it had begun
        }
        life.StopApplication();
    }

    /// <returns>False if the door has to be opened anew.</returns>
    private async Task<bool> HostAsync(CancellationToken stop)
    {
        var me = await identity.GetAsync(stop);
        var game = await StartGameAsync(stop);
        try
        {
            var lasting = new LastingSession(game);
            // Whoever has a code was invited: there is nobody here to ask
            var open = await doors.OpenAsync(me, lasting, (_, _) => Task.FromResult(true), stop);
            if (!open.IsSuccess)
            {
                LogNoDoor(open.Error.Value);
                Environment.ExitCode = 1;
                return true;
            }
            await using var door = open.Value;  // Sends everybody their progress, and only then does the server below end
            using var shown = opened.Show(door);
            LogOpen(door.Port, door.Router);
            while (true)
            {
                if (await pulse.HangsAsync(game, stop))
                {
                    LogHangs();
                    game.Kill();
                    await game.Ended;
                }
                else
                {
                    LogCrashed();
                }
                KeepLog();
                await door.SendHomeAsync();  // As it was last saved. The rest is lost with the server
                await game.DisposeAsync();
                await Task.Delay(restarts.NextWait(), clock, stop);
                game = await StartGameAsync(stop);
                if (!lasting.TryReplace(game))
                {
                    LogOtherPorts();
                    return false;
                }
            }
        }
        finally
        {
            if (!await game.StopAsync())
            {
                LogNotSaved();
            }
            await game.DisposeAsync();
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

    [LoggerMessage(LogLevel.Error, "The game server has crashed. Everybody is sent home, and it starts again")]
    private partial void LogCrashed();

    [LoggerMessage(LogLevel.Error, "The game server no longer answers. It is ended by force, everybody is sent home, and it starts again")]
    private partial void LogHangs();

    [LoggerMessage(LogLevel.Warning, "The log of the crash could not be kept")]
    private partial void LogNotKept(Exception fault);

    [LoggerMessage(LogLevel.Error, "The game server did not start: {Error}. Again in {Wait}")]
    private partial void LogNoStart(PlayError error, TimeSpan wait);

    [LoggerMessage(LogLevel.Warning, "The game server has other ports than before, so the codes from before no longer work")]
    private partial void LogOtherPorts();

    [LoggerMessage(LogLevel.Error, "The game server did not end by itself. The last minutes of progress may be missing")]
    private partial void LogNotSaved();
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
