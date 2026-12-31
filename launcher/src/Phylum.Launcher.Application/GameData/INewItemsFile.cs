using Phylum.Launcher.Domain.Games;

namespace Phylum.Launcher.Application.GameData;

/// <summary>What the game needs beside its own files to show the server's new items. Without it they have no name there.</summary>
public interface INewItemsFile
{
    /// <summary>Whether it is there, made from this game and in the form that this launcher writes.</summary>
    Task<bool> IsWrittenAsync(GameInstallation game, CancellationToken cancellation);

    /// <summary>Whether anything of ours is there at all, also from another version.</summary>
    Task<bool> IsThereAsync(GameInstallation game, CancellationToken cancellation);

    /// <returns>False if it cannot be written, such as while the game runs. The log says why.</returns>
    Task<bool> WriteAsync(GameInstallation game, CancellationToken cancellation);

    /// <summary>Takes away what we made, and nothing else.</summary>
    /// <returns>False if it cannot be taken away now.</returns>
    Task<bool> RemoveAsync(GameInstallation game, CancellationToken cancellation);
}
