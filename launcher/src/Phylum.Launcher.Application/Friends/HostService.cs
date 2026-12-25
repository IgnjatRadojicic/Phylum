using Phylum.Launcher.Application.Common;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Application.Friends;

/// <summary>Opens this computer's server to friends. The player's own game can be closed and started again meanwhile.</summary>
public sealed class HostService(ServerRunner runner, IFriendDoor door)
{
    public async Task<Result<OpenServer, HostError>> OpenAsync(Profile host, Func<Visitor, CancellationToken, Task<bool>> ask, CancellationToken cancellation = default)
    {
        var start = await runner.UseAsync(cancellation);
        if (!start.IsSuccess)
        {
            return start.Error == PlayError.AlreadyPlaying ? HostError.AlreadyPlaying : HostError.ServerDidNotStart;
        }
        OpenServer? opened = null;
        try
        {
            var open = await door.OpenAsync(host, start.Value.Session, ask, cancellation);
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

public sealed class OpenServer(ServerUse server, IOpenDoor door) : IAsyncDisposable
{
    public IOpenDoor Door => door;

    public async ValueTask DisposeAsync()
    {
        try
        {
            await door.DisposeAsync();
        }
        finally
        {
            await server.DisposeAsync();
        }
    }
}
