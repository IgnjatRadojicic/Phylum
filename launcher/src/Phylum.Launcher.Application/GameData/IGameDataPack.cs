namespace Phylum.Launcher.Application.GameData;

/// <summary>What the server reads out of the game, in one file.</summary>
public interface IGameDataPack
{
    /// <param name="progress">From 0 to 1.</param>
    Task WriteAsync(Stream target, IProgress<double> progress, CancellationToken cancellation);
}
