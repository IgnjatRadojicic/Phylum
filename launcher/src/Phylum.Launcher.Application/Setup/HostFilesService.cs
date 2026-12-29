using Phylum.Launcher.Application.GameData;

namespace Phylum.Launcher.Application.Setup;

/// <summary>
/// For somebody who hosts a public server on another computer: that one needs parts of the game, and has none. Here is the game, so the
/// launcher makes a file to be copied there. It comes from the player's own copy and is for their own server only.
/// </summary>
public sealed class HostFilesService(SetupService setup, IHostCatalogue catalogue, IGameDataPack pack)
{
    /// <summary>As docker/package/setup.sh looks for it.</summary>
    public const string FileName = "phylum-game-data", FileEnding = "tar.gz";

    /// <param name="progress">Of the setup if that has to run first, and then of the packing as <see cref="SetupStage.PackForHost"/>.</param>
    /// <returns>Why it could not be made, or null.</returns>
    public async Task<SetupError?> WriteAsync(Stream target, IProgress<SetupProgress> progress, CancellationToken cancellation = default)
    {
        if (await setup.RunAsync(progress, cancellation) is { } error)
        {
            return error;
        }
        try
        {
            progress.Report(new SetupProgress(SetupStage.PackForHost, 0));
            await catalogue.WriteAsync(cancellation);
            await pack.WriteAsync(target, new Packing(progress), cancellation);
            progress.Report(new SetupProgress(SetupStage.PackForHost, 1));
            return null;
        }
        catch (InvalidDataException)
        {
            return SetupError.GameDamaged;
        }
        catch (Exception fault) when (fault is IOException or UnauthorizedAccessException)
        {
            return SetupError.CannotWrite;
        }
    }

    private sealed class Packing(IProgress<SetupProgress> whole) : IProgress<double>
    {
        public void Report(double value) => whole.Report(new SetupProgress(SetupStage.PackForHost, Math.Clamp(value, 0, 1)));
    }
}
