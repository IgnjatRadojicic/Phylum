namespace Phylum.Launcher.Application.GameData;

/// <summary>The names and pictures of heroes and items, for the pages where a host gives them to players. They come from the host's own game, and only their server has them.</summary>
public interface IHostCatalogue
{
    /// <summary>Does nothing if it is there already, from this game.</summary>
    /// <exception cref="InvalidDataException">A file of the game is damaged.</exception>
    /// <exception cref="IOException">It cannot be written.</exception>
    Task WriteAsync(CancellationToken cancellation = default);
}
