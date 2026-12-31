using Phylum.Launcher.Application.Games;

namespace Phylum.Launcher.Application.Setup;

public sealed class FindGameStep(GameService games) : ISetupStep
{
    public SetupStage Stage => SetupStage.FindGame;

    public async Task<bool> IsDoneAsync(CancellationToken cancellation) => await games.GetAsync(cancellation) is not null;

    public async Task<SetupError?> RunAsync(IProgress<double> progress, CancellationToken cancellation) =>
        (await games.FindAsync(cancellation)) switch
        {
            { IsSuccess: true } => null,
            { Error: GameError.LaterGame } => SetupError.OnlyLaterGame,
            _ => SetupError.GameNotFound,
        };
}
