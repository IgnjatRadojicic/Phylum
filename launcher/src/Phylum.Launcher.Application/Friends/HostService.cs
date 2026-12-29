using Phylum.Launcher.Application.Common;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Application.Friends;

/// <summary>Opens this computer's server to friends. The player's own game can be closed and started again meanwhile.</summary>
public sealed class HostService(ServerRunner runner, IFriendDoor door, FriendService friends, IPastVisitors past, TimeProvider clock)
{
    /// <param name="ask">As in <see cref="InvitedFriends"/>.</param>
    public async Task<Result<OpenServer, HostError>> OpenAsync(Profile host, Func<Visitor, CancellationToken, Task<HostAnswer>> ask, CancellationToken cancellation = default)
    {
        var start = await runner.UseAsync(cancellation);
        if (!start.IsSuccess)
        {
            return start.Error == PlayError.AlreadyPlaying ? HostError.AlreadyPlaying : HostError.ServerDidNotStart;
        }
        OpenServer? opened = null;
        try
        {
            var open = await door.OpenAsync(host, RunningFleets.Of(start.Value.Session), new InvitedFriends(host, ask, friends, past, clock), cancellation);
            return open.IsSuccess ? opened = new OpenServer(start.Value, open.Value) : open.Error.Value;
        }
        finally
        {
            if (opened is null)
            {
                await start.Value.DisposeAsync();
            }
        }
    }
}

/// <summary>The door to the running server. If the server crashes, the door closes by itself.</summary>
public sealed class OpenServer : IAsyncDisposable
{
    private readonly ServerUse _server;
    private readonly Lazy<Task> _closing;
    private readonly Lock _gate = new();
    private Action? _broke;
    private bool _isBroken;

    public OpenServer(ServerUse server, IOpenDoor door)
    {
        (_server, Door) = (server, door);
        _closing = new Lazy<Task>(CloseAsync);
        _ = WatchAsync();
    }

    public IOpenDoor Door { get; }

    /// <summary>The game server is gone without being asked to. Everybody was sent home and the door is closed. Called from any thread, once at most.
    /// At once for whoever comes only after that.</summary>
    public event Action? Broke
    {
        add
        {
            lock (_gate)
            {
                if (!_isBroken)
                {
                    _broke += value;
                    return;
                }
            }
            value?.Invoke();
        }
        remove
        {
            lock (_gate)
            {
                _broke -= value;
            }
        }
    }

    public async ValueTask DisposeAsync() => await _closing.Value;

    private async Task WatchAsync()
    {
        await _server.Session.Ended;
        if (_closing.IsValueCreated)
        {
            return;  // We have ended it ourselves
        }
        try
        {
            await _closing.Value;
        }
        finally
        {
            Action? told;
            lock (_gate)
            {
                _isBroken = true;
                told = _broke;
            }
            told?.Invoke();
        }
    }

    private async Task CloseAsync()
    {
        try
        {
            await Door.DisposeAsync();
        }
        finally
        {
            await _server.DisposeAsync();
        }
    }
}
