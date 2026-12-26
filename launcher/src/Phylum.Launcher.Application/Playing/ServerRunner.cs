using Phylum.Launcher.Application.Common;

namespace Phylum.Launcher.Application.Playing;

/// <summary>
/// Keeps one server running as long as anybody here needs it: the player's own game, or friends who are let in. Whoever
/// comes first starts it, and with the last one it ends. One that has crashed is not used any more.
/// </summary>
public sealed class ServerRunner(IGameServer server) : IDisposable
{
    private readonly SemaphoreSlim _oneAtATime = new(1);
    private RunningServer? _running;

    public void Dispose() => _oneAtATime.Dispose();

    public async Task<Result<ServerUse, PlayError>> UseAsync(CancellationToken cancellation = default)
    {
        await _oneAtATime.WaitAsync(cancellation);
        try
        {
            if (_running is { Session.Ended.IsCompleted: true } crashed)
            {
                _running = null;
                await crashed.Session.DisposeAsync();  // It holds the saves, and the next server needs them. Whoever still uses it hears that it is gone
            }
            if (_running is null)
            {
                var start = await server.StartAsync(cancellation);
                if (!start.IsSuccess)
                {
                    return start.Error.Value;
                }
                _running = new RunningServer(start.Value);
            }
            ++_running.Users;
            return new ServerUse(this, _running);
        }
        finally
        {
            _oneAtATime.Release();
        }
    }

    /// <summary>The computer is about to shut down: ends the server at once and well, also for those who still use it.</summary>
    public async Task SaveNowAsync()
    {
        await _oneAtATime.WaitAsync();
        try
        {
            if (_running is { } running)
            {
                await running.Session.StopAsync();
            }
        }
        finally
        {
            _oneAtATime.Release();
        }
    }

    /// <returns>Whether everything is saved. True while others go on: then it is still being saved.</returns>
    internal async Task<bool> LeaveAsync(RunningServer running)
    {
        await _oneAtATime.WaitAsync();
        try
        {
            if (--running.Users > 0)
            {
                return !running.Session.Ended.IsCompleted;
            }
            if (_running == running)
            {
                _running = null;
            }
            await using (running.Session)
            {
                return await running.Session.StopAsync();
            }
        }
        finally
        {
            _oneAtATime.Release();
        }
    }
}

internal sealed class RunningServer(IServerSession session)
{
    public IServerSession Session => session;

    public int Users { get; set; }
}

/// <summary>One's part in the running server. To be ended by <see cref="EndAsync"/> or by disposing of it.</summary>
public sealed class ServerUse : IAsyncDisposable
{
    private readonly ServerRunner _runner;
    private readonly RunningServer _running;
    private Task<bool>? _end;

    internal ServerUse(ServerRunner runner, RunningServer running) => (_runner, _running) = (runner, running);

    public IServerSession Session => _running.Session;

    /// <returns>Whether everything is saved.</returns>
    public Task<bool> EndAsync() => _end ??= _runner.LeaveAsync(_running);

    public async ValueTask DisposeAsync() => await EndAsync();
}
