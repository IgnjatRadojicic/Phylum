using Phylum.Launcher.Application.Common;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Application.Friends;

/// <summary>Goes to a friend's server with an invitation.</summary>
public interface IFriendVisit
{
    /// <summary>Returns once the host has let us in and has our heroes. That can take as long as they need to click.</summary>
    Task<Result<IVisit, JoinError>> StartAsync(Profile profile, Invitation invitation, IProgress<JoinStage> progress, CancellationToken cancellation);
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

    /// <summary>As many friends are there as fit in a party.</summary>
    Full,

    /// <summary>The two launchers do not have the same version.</summary>
    OtherVersion,

    /// <summary>The game runs already on this computer.</summary>
    AlreadyPlaying,

    /// <summary>Another program has a port that the server's levels need. The log names it.</summary>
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
