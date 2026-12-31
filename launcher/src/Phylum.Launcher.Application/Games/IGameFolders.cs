using Phylum.Launcher.Domain.Games;

namespace Phylum.Launcher.Application.Games;

/// <summary>Knows where games usually are on this computer, and what a Darkspore folder looks like.</summary>
public interface IGameFolders
{
    /// <summary>Folders worth a look, the likeliest first. The game need not be in any of them.</summary>
    Task<IReadOnlyList<string>> SuggestAsync(CancellationToken cancellation);

    /// <summary>The same for a later game (<see cref="GameInstallation.IsLater"/>), which came from EA's own shop.</summary>
    Task<IReadOnlyList<string>> SuggestForLaterAsync(CancellationToken cancellation);

    /// <summary>The game in this very folder, or null if it is not there or not complete.</summary>
    Task<GameInstallation?> ReadAsync(string folder, CancellationToken cancellation);
}
