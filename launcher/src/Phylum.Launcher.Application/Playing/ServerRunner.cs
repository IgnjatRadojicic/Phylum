using Phylum.Launcher.Application.Common;

namespace Phylum.Launcher.Application.Playing;

/// <summary>
/// Keeps one server running as long as anybody here needs it: the player's own game, or friends who are let in. Whoever
/// comes first starts it, and with the last one it ends.
/// </summary>
public sealed class ServerRunner(IGameServer server) : IDisposable
{
    private readonly SemaphoreSlim _oneAtATime = new(1);
    private IServerSession? _session;
    private int _users;

    public void Dispose() => _oneAtATime.Dispose();

    public async Task<Result<ServerUse, PlayError>> UseAsync(CancellationToken cancellation = default)
    {
        await _oneAtATime.WaitAsync(cancellation);
        try
        {
            if (_session is null)
            {
                var start = await server.StartAsync(cancellation);
                if (!start.IsSuccess)
                {
                    return start.Error.Value;
                }
                _session = start.Value;
            }
            ++_users;
            return new ServerUse(this, _session);
        }
        finally
        {
            _oneAtATime.Release();
        }
    }

    /// <returns>Whether everything is saved. True while others go on: then it is still being saved.</returns>
    internal async Task<bool> LeaveAsync(IServerSession session)
    {
        await _oneAtATime.WaitAsync();
        try
        {
            if (--_users > 0)
            {
                return true;
            }
            _session = null;
            await using (session)
            {
                return await session.StopAsync();
            }
        }
        finally
        {
            _oneAtATime.Release();
        }
    }
}

/// <summary>One's part in the running server. To be ended by <see cref="EndAsync"/> or by disposing of it.</summary>
public sealed class ServerUse(ServerRunner runner, IServerSession session) : IAsyncDisposable
{
    private Task<bool>? _end;

    public IServerSession Session => session;

    /// <returns>Whether everything is saved.</returns>
    public Task<bool> EndAsync() => _end ??= runner.LeaveAsync(session);

    public async ValueTask DisposeAsync() => await EndAsync();
}
