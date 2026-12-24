using Phylum.Launcher.Application.Setup;
using Phylum.Launcher.Domain.Games;

namespace Phylum.Launcher.Application.GameData;

/// <summary>Takes something out of the game and writes it as the server reads it.</summary>
public interface IGameDataWriter
{
    /// <summary>The part of the setup that this is.</summary>
    SetupStage Stage { get; }

    /// <summary>Whether it is all there, from this game and in the form that this launcher writes.</summary>
    Task<bool> IsWrittenAsync(GameInstallation game, CancellationToken cancellation);

    /// <param name="progress">Takes how much is written, from 0 to 1.</param>
    /// <exception cref="InvalidDataException">A file of the game is damaged.</exception>
    /// <exception cref="IOException">The result cannot be written.</exception>
    Task WriteAsync(GameInstallation game, IProgress<double> progress, CancellationToken cancellation);
}
