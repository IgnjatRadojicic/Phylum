using Phylum.Launcher.Application.GameData;
using Phylum.Launcher.Domain.Games;

namespace Phylum.Launcher.Application.Tests;

internal sealed class MemoryNewItemsFile : INewItemsFile
{
    public bool IsThere { get; set; }

    /// <summary>As while the game runs.</summary>
    public bool IsLocked { get; set; }

    public Task<bool> IsWrittenAsync(GameInstallation game, CancellationToken cancellation) => Task.FromResult(IsThere);

    public Task<bool> IsThereAsync(GameInstallation game, CancellationToken cancellation) => Task.FromResult(IsThere);

    public Task<bool> WriteAsync(GameInstallation game, CancellationToken cancellation) => ChangeAsync(true);

    public Task<bool> RemoveAsync(GameInstallation game, CancellationToken cancellation) => ChangeAsync(false);

    private Task<bool> ChangeAsync(bool isThere)
    {
        IsThere = IsLocked ? IsThere : isThere;
        return Task.FromResult(!IsLocked);
    }
}
