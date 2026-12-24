using Phylum.Launcher.Application.GameData;
using Phylum.Launcher.Application.Games;

namespace Phylum.Launcher.Application.Setup;

/// <summary>Gives the server a part of the game's data. Runs again when the player has another version of the game.</summary>
public sealed class GameDataStep(IGameDataWriter writer, GameService games) : ISetupStep
{
    public SetupStage Stage => writer.Stage;

    public async Task<bool> IsDoneAsync(CancellationToken cancellation) =>
        await games.GetAsync(cancellation) is { } game && await writer.IsWrittenAsync(game, cancellation);

    public async Task<SetupError?> RunAsync(IProgress<double> progress, CancellationToken cancellation)
    {
        if (await games.GetAsync(cancellation) is not { } game)
        {
            return SetupError.GameNotFound;
        }
        try
        {
            await writer.WriteAsync(game, progress, cancellation);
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
}
