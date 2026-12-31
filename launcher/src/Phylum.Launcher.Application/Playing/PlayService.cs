using Phylum.Launcher.Application.GameData;
using Phylum.Launcher.Application.Games;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Application.Playing;

/// <summary>Plays the game on this computer's server, from the click on Play until the last progress is saved.</summary>
public sealed class PlayService(GameService games, ServerRunner server, IGameClient client, NewItemsService newItems)
{
    /// <returns>What went wrong, or null.</returns>
    public async Task<PlayError?> PlayAsync(Profile profile, IProgress<PlayStage> progress, CancellationToken cancellation = default)
    {
        if (await games.GetAsync(cancellation) is not { } game)
        {
            return PlayError.GameNotFound;
        }
        if (client.FindProblem(game) is { } problem)
        {
            return problem;
        }
        var showsNewItems = await newItems.AreShownAsync(game, cancellation);
        progress.Report(PlayStage.StartingServer);
        var start = await server.UseAsync(cancellation);
        if (!start.IsSuccess)
        {
            return start.Error;
        }
        await using var use = start.Value;
        progress.Report(PlayStage.StartingGame);
        var error = await client.RunAsync(game, use.Session.Ports, profile.Save, showsNewItems, NewTicketAsync, () => progress.Report(PlayStage.Playing));
        progress.Report(PlayStage.Saving);
        var isSaved = await use.EndAsync();
        return error ?? (isSaved ? null : PlayError.ServerBroke);

        async Task<SignInTicket> NewTicketAsync()
        {
            var ticket = SignInTicket.New();
            await use.Session.AdmitAsync(Player.Of(profile, showsNewItems), ticket);
            return ticket;
        }
    }
}
