using Phylum.Launcher.Application.Common;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Launcher.Domain.Servers;

namespace Phylum.Launcher.Application.Friends;

/// <summary>Goes to a friend's server.</summary>
public interface IFriendVisit
{
    /// <summary>Returns once the host has let us in and has our heroes. That can take as long as they need to click.</summary>
    Task<Result<IVisit, JoinError>> StartAsync(Profile profile, JoinRequest request, IProgress<JoinStage> progress, CancellationToken cancellation);

    /// <summary>Whether a friend's server is open and can be reached. They are not asked, and see nothing of it.</summary>
    Task<bool> IsOpenAsync(Profile profile, FriendEntry host, CancellationToken cancellation);
}

/// <summary>Where to go, and what to say there. One of the first three is needed.</summary>
public sealed record JoinRequest
{
    /// <inheritdoc cref="Player.ShowsNewItems"/>
    public bool ShowsNewItems { get; init; }

    /// <summary>A friend's code, or a server's.</summary>
    public Invitation? Invitation { get; init; }

    /// <summary>Without a code: they have us in their list.</summary>
    public FriendEntry? Friend { get; init; }

    public ServerAddress? Address { get; init; }

    /// <summary>What we want to be called there, at the first visit. Null: as our profile. A server with accounts keeps it from then on.</summary>
    public ProfileName? Name { get; init; }

    /// <summary>To get an account back whose key is lost. The key of our profile takes its place.</summary>
    public RecoveryCode? Recovery { get; init; }

    /// <summary>
    /// Go in although the server has another key than at our first visit. Only if the player has asked the admin: it may be somebody else's.
    /// </summary>
    public bool TrustsNewKey { get; init; }

    /// <summary>
    /// Asked if the server has more than one fleet, and again if the one that was chosen is full by then. Null: <see cref="FleetMenu.TakeUsualAsync"/>.
    /// The token ends when nobody waits for the answer any more.
    /// </summary>
    public Func<FleetMenu, CancellationToken, Task<int>>? ChooseFleet { get; init; }

    /// <summary>Hears the host's words if we are not let in, such as why somebody is banned.</summary>
    public Action<HostWord>? HostSays { get; init; }
}

/// <param name="Until">Null if it has no end.</param>
public sealed record HostWord(string Text, DateTimeOffset? Until);

/// <summary>We are in. The host's server looks to our game as if it ran here.</summary>
public interface IVisit : IAsyncDisposable
{
    ServerPorts Ports { get; }

    /// <summary>The account that our game signs in with there.</summary>
    SaveKey Account { get; }

    Task<SignInTicket> NewTicketAsync();

    /// <summary>Whether we have an account there and no recovery code yet.</summary>
    bool NeedsRecoveryCode { get; }

    /// <summary>A recovery code for our account there. Null if the server gave none.</summary>
    Task<RecoveryCode?> NewRecoveryCodeAsync();

    /// <summary>The player has written it down. Without this, the server makes another one at the next visit.</summary>
    Task ConfirmRecoveryCodeAsync();

    /// <summary>Why the host has sent us away. Null: they have not, or did not say.</summary>
    string? LastWord { get; }

    /// <summary>After our game is closed: gets the last progress and says goodbye.</summary>
    /// <returns>Whether the progress is here.</returns>
    Task<bool> LeaveAsync();
}

public enum JoinStage
{
    Connecting,
    WaitingForHost,
    SendingHeroes,
    StartingGame,
    Playing,
    Saving,
}

public enum JoinError
{
    /// <summary>It is no code, or a part of it is missing.</summary>
    WrongCode,

    /// <summary>The code has ended, or somebody has used it.</summary>
    OldCode,

    /// <summary>Nobody answered: the host is not open, or their router lets nobody in.</summary>
    NotReached,

    HostSaidNo,

    /// <summary>The server has a whitelist and we are not on it. Its admin sees now that we want to join.</summary>
    NotOnList,

    /// <summary>The host's words come with it (<see cref="JoinRequest.HostSays"/>).</summary>
    Banned,

    /// <summary>The host has sent us away. We can come back, at once or after a while. Their words come with it, as above.</summary>
    SentAway,

    /// <summary>Somebody else has our name there. Choose another with <see cref="JoinRequest.Name"/>.</summary>
    NameTaken,

    /// <summary>Too many new players came from our address lately. Tomorrow it works again.</summary>
    TooManyNew,

    /// <summary>Too many new players are joining there right now, from everywhere. In an hour it works again.</summary>
    TooManyNewThere,
    WrongRecoveryCode,

    /// <summary>Our profile has an account there already, so it cannot take another one back.</summary>
    HasAccount,

    /// <summary>We came without a code, and the host has us no longer in their list. So they are no longer in ours either.</summary>
    NotAFriend,

    /// <summary>As many friends are there as fit in a party.</summary>
    Full,

    /// <summary>The server is there, but its game server is not, or not yet.</summary>
    NotReady,

    /// <summary>
    /// The server has another key than at our first visit. Its admin has set it up anew, or somebody poses as it
    /// (<see cref="JoinRequest.TrustsNewKey"/>).
    /// </summary>
    ServerChanged,

    /// <summary>The two launchers do not have the same version.</summary>
    OtherVersion,

    /// <summary>The game runs already on this computer.</summary>
    AlreadyPlaying,

    /// <summary>This computer has no free port left. Hardly ever.</summary>
    PortTaken,

    NoEncryption,
    GameNotFound,

    /// <summary>These three as in <see cref="Playing.PlayError"/>.</summary>
    ProgramsMissing,
    ProtonMissing,
    OtherGameVersion,

    /// <summary>See the log. The game itself could not be started.</summary>
    GameDidNotStart,

    /// <summary>The connection broke off. The progress is as the host sent it last.</summary>
    ConnectionLost,
}
