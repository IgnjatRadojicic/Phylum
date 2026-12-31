using Phylum.Launcher.Application.GameData;
using Phylum.Launcher.Application.Games;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Launcher.Domain.Servers;

namespace Phylum.Launcher.Application.Friends;

/// <summary>Plays on a friend's server, from the click until our progress is back here.</summary>
public sealed class JoinService(GameService games, IFriendVisit visits, IGameClient client, NewItemsService newItems, TimeProvider clock)
{
    /// <param name="code">A friend's code, or the address of a server, such as <c>play.example.com</c>.</param>
    /// <param name="cancellation">
    /// Also during the game: gets the progress and leaves the host. The game stays open and says that it lost the connection.
    /// </param>
    /// <returns>What went wrong, or null.</returns>
    public async Task<JoinError?> JoinAsync(Profile me, string code, IProgress<JoinStage> progress, JoinWishes? wishes = null, CancellationToken cancellation = default)
    {
        var request = new JoinRequest { Name = wishes?.Name, Recovery = wishes?.Recovery, TrustsNewKey = wishes?.TrustsNewKey ?? false, HostSays = wishes?.HostSays, ChooseFleet = wishes?.ChooseFleet };
        if (ServerAddress.TryRead(code, out var address))
        {
            request = request with { Address = address };
        }
        else if (!Invitation.TryRead(code, out var invitation))
        {
            return JoinError.WrongCode;
        }
        else if (invitation.Expires <= clock.GetUtcNow())
        {
            return JoinError.OldCode;
        }
        else
        {
            request = request with { Invitation = invitation };
        }
        return await JoinAsync(me, request, progress, wishes?.ShowRecoveryCode, cancellation);
    }

    /// <summary>The same without a code.</summary>
    public Task<JoinError?> JoinAsync(Profile me, FriendEntry friend, IProgress<JoinStage> progress, CancellationToken cancellation = default) =>
        JoinAsync(me, new JoinRequest { Friend = friend }, progress, showRecoveryCode: null, cancellation);

    private async Task<JoinError?> JoinAsync(Profile me, JoinRequest request, IProgress<JoinStage> progress, Func<string, CancellationToken, Task>? showRecoveryCode, CancellationToken cancellation)
    {
        if (await games.GetAsync(cancellation) is not { } game)
        {
            return JoinError.GameNotFound;
        }
        if (client.FindProblem(game) is { } problem)
        {
            return Of(problem);  // Before the friend is asked for nothing
        }
        var showsNewItems = await newItems.AreShownAsync(game, cancellation);
        var start = await visits.StartAsync(me, request with { ShowsNewItems = showsNewItems }, progress, cancellation);
        if (!start.IsSuccess)
        {
            return start.Error;
        }
        await using var visit = start.Value;
        cancellation.ThrowIfCancellationRequested();  // Given up in the moment in which the host said yes
        if (visit.NeedsRecoveryCode && showRecoveryCode is { } show && await visit.NewRecoveryCodeAsync() is { } recovery)
        {
            await show(recovery.ToCode(), cancellation);  // Before the game covers everything
            await visit.ConfirmRecoveryCodeAsync();
        }
        progress.Report(JoinStage.StartingGame);
        var playing = client.RunAsync(game, visit.Ports, visit.Account, showsNewItems, visit.NewTicketAsync, () => progress.Report(JoinStage.Playing));
        var error = await Task.WhenAny(playing, Task.Delay(Timeout.Infinite, cancellation)) == playing ? await playing : null;
        progress.Report(JoinStage.Saving);
        var isSaved = await visit.LeaveAsync();
        if (visit.LastWord is { } word)
        {
            request.HostSays?.Invoke(new HostWord(word, Until: null));
            return JoinError.SentAway;
        }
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

/// <summary>What only a server with accounts needs to know.</summary>
public sealed record JoinWishes
{
    /// <inheritdoc cref="JoinRequest.Name"/>
    public ProfileName? Name { get; init; }

    /// <inheritdoc cref="JoinRequest.Recovery"/>
    public RecoveryCode? Recovery { get; init; }

    /// <inheritdoc cref="JoinRequest.TrustsNewKey"/>
    public bool TrustsNewKey { get; init; }

    /// <inheritdoc cref="JoinRequest.HostSays"/>
    public Action<HostWord>? HostSays { get; init; }

    /// <inheritdoc cref="JoinRequest.ChooseFleet"/>
    public Func<FleetMenu, CancellationToken, Task<int>>? ChooseFleet { get; init; }

    /// <summary>Shows the player the recovery code of their new account. The game starts once they have written it down.</summary>
    public Func<string, CancellationToken, Task>? ShowRecoveryCode { get; init; }
}
