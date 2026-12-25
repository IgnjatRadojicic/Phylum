using Phylum.Launcher.Application.Friends;

namespace Phylum.Launcher.Infrastructure.Friends;

internal sealed class UpnpRouter : IRouter
{
    public Task<RouterDoor> OpenAsync(int port, CancellationToken cancellation) => Task.FromResult(new RouterDoor(RouterAnswer.ByHand, null, null));
}
