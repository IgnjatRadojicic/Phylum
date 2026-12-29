using Phylum.Launcher.Application.Common;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Application.Friends;

/// <summary>Goes to a friend's server.</summary>
public interface IFriendVisit
{
    /// <summary>Returns once the host has let us in and has our heroes. That can take as long as they need to click.</summary>
    Task<Result<IVisit, JoinError>> StartAsync(Profile profile, JoinRequest request, IProgress<JoinStage> progress, CancellationToken cancellation);

    /// <summary>Whether a friend's server is open and can be reached. They are not asked, and see nothing of it.</summary>
    Task<bool> IsOpenAsync(Profile profile, FriendEntry host, CancellationToken cancellation);
}

/// <summary>Where to go. One of the two is needed.</summary>
public sealed record JoinRequest
{
    public Invitation? Invitation { get; init; }

    /// <summary>Without a code: they have us in their list.</summary>
    public FriendEntry? Friend { get; init; }
}

/// <summary>We are in. The host's server looks to our game as if it ran here.</summary>
public interface IVisit : IAsyncDisposable
{
    ServerPorts Ports { get; }

    /// <summary>The account that our game signs in with there.</summary>
    SaveKey Account { get; }

    Task<SignInTicket> NewTicketAsync();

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

    /// <summary>We came without a code, and the host has us no longer in their list. So they are no longer in ours either.</summary>
    NotAFriend,

    /// <summary>As many friends are there as fit in a party.</summary>
    Full,

    /// <summary>The two launchers do not have the same version.</summary>
    OtherVersion,

    /// <summary>The game runs already on this computer, or another program has its ports.</summary>
    AlreadyPlaying,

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
