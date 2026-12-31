using Phylum.Launcher.Domain.Games;

namespace Phylum.Launcher.Application.GameData;

/// <summary>What the game needs beside its own files to show the server's new items. Without it they have no name there.</summary>
public interface INewItemsFile
{
    /// <summary>Whether it is there, made from these games and in the form that this launcher writes.</summary>
    Task<bool> IsWrittenAsync(GameInstallation game, GameInstallation? later, CancellationToken cancellation);

    /// <param name="later">Gives the items the looks that EA made for them. Without it they have similar ones.</param>
    /// <returns>False if it cannot be written. The log says why.</returns>
    Task<bool> WriteAsync(GameInstallation game, GameInstallation? later, CancellationToken cancellation);
}
