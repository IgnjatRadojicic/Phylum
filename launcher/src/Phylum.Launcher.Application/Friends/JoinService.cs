using Phylum.Launcher.Application.Games;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Application.Friends;

/// <summary>Plays on a friend's server, from the click until our progress is back here.</summary>
public sealed class JoinService(GameService games, IFriendVisit visits, IGameClient client, TimeProvider clock)
{
    /// <param name="cancellation">
    /// Also during the game: gets the progress and leaves the host. The game stays open and says that it lost the connection.
    /// </param>
    /// <returns>What went wrong, or null.</returns>
    public async Task<JoinError?> JoinAsync(Profile me, string code, IProgress<JoinStage> progress, CancellationToken cancellation = default)
    {
        if (!Invitation.TryRead(code, out var invitation))
        {
            return JoinError.WrongCode;
        }
        return invitation.Expires <= clock.GetUtcNow() ? JoinError.OldCode : await JoinAsync(me, new JoinRequest { Invitation = invitation }, progress, cancellation);
    }

    /// <summary>The same without a code.</summary>
    public Task<JoinError?> JoinAsync(Profile me, FriendEntry friend, IProgress<JoinStage> progress, CancellationToken cancellation = default) =>
        JoinAsync(me, new JoinRequest { Friend = friend }, progress, cancellation);

    private async Task<JoinError?> JoinAsync(Profile me, JoinRequest request, IProgress<JoinStage> progress, CancellationToken cancellation)
    {
        if (await games.GetAsync(cancellation) is not { } game)
        {
            return JoinError.GameNotFound;
        }
        if (client.FindProblem(game) is { } problem)
        {
            return Of(problem);  // Before the friend is asked for nothing
        }
        var start = await visits.StartAsync(me, request, progress, cancellation);
        if (!start.IsSuccess)
        {
            return start.Error;
        }
        await using var visit = start.Value;
        cancellation.ThrowIfCancellationRequested();  // Given up in the moment in which the host said yes
        progress.Report(JoinStage.StartingGame);
        var playing = client.RunAsync(game, visit.Ports, visit.Account, visit.NewTicketAsync, () => progress.Report(JoinStage.Playing));
        var error = await Task.WhenAny(playing, Task.Delay(Timeout.Infinite, cancellation)) == playing ? await playing : null;
        progress.Report(JoinStage.Saving);
        var isSaved = await visit.LeaveAsync();
        return error is { } reason ? Of(reason) : isSaved ? null : JoinError.ConnectionLost;
    }

    private static JoinError Of(PlayError error) => error switch
    {
        PlayError.ProgramsMissing => JoinError.ProgramsMissing,
        PlayError.ProtonMissing => JoinError.ProtonMissing,
        PlayError.OtherGameVersion => JoinError.OtherGameVersion,
        PlayError.GameIsOpen => JoinError.AlreadyPlaying,
        _ => JoinError.GameDidNotStart,
    };
}
