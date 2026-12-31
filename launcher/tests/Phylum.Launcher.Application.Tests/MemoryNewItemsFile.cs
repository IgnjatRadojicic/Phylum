using Phylum.Launcher.Application.GameData;
using Phylum.Launcher.Domain.Games;

namespace Phylum.Launcher.Application.Tests;

internal sealed class MemoryNewItemsFile : INewItemsFile
{
    public (GameInstallation Game, GameInstallation? Later)? Written { get; set; }

    /// <summary>As with a full disk.</summary>
    public bool Fails { get; set; }

    public Task<bool> IsWrittenAsync(GameInstallation game, GameInstallation? later, CancellationToken cancellation) => Task.FromResult(Written == (game, later));

    public Task<bool> WriteAsync(GameInstallation game, GameInstallation? later, CancellationToken cancellation)
    {
        Written = Fails ? null : (game, later);
        return Task.FromResult(!Fails);
    }
}
