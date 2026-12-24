using Phylum.Launcher.Application.Games;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Application.Playing;

/// <summary>Plays the game alone, from the click on Play until the last progress is saved.</summary>
public sealed class PlayService(GameService games, IGameServer server, IGameClient client)
{
    /// <returns>What went wrong, or null.</returns>
    public async Task<PlayError?> PlayAsync(Profile profile, IProgress<PlayStage> progress, CancellationToken cancellation = default)
    {
        if (await games.GetAsync(cancellation) is not { } game)
        {
            return PlayError.GameNotFound;
        }
        progress.Report(PlayStage.StartingServer);
        var start = await server.StartAsync(cancellation);
        if (!start.IsSuccess)
        {
            return start.Error;
        }
        await using var session = start.Value;
        progress.Report(PlayStage.StartingGame);
        var error = await client.RunAsync(game, session.Ports, profile.Save, NewTicketAsync, () => progress.Report(PlayStage.Playing));
        progress.Report(PlayStage.Saving);
        var isSaved = await session.StopAsync();
        return error ?? (isSaved ? null : PlayError.ServerBroke);

        async Task<SignInTicket> NewTicketAsync()
        {
            var ticket = SignInTicket.New();
            await session.AdmitAsync(profile, ticket);
            return ticket;
        }
    }
}
