using System.Net;
using Phylum.Launcher.Application.Common;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Application.Friends;

/// <summary>Lets friends on other computers onto this computer's server.</summary>
public interface IFriendDoor
{
    /// <param name="ask">Whether to let somebody in who has the code or is a friend. Asked once for each, not again when they come back.</param>
    Task<Result<IOpenDoor, HostError>> OpenAsync(Profile host, IServerSession server, Func<Visitor, CancellationToken, Task<HostAnswer>> ask, CancellationToken cancellation);
}

/// <summary>Open until it is disposed of. That sends every friend their progress first.</summary>
public interface IOpenDoor : IAsyncDisposable
{
    /// <summary>
    /// A code for all friends, in place of the last one, which stops working. The host is asked about everybody who brings it, but not
    /// again about those they have refused or sent away since.
    /// </summary>
    Invitation Invite();

    /// <summary>Whether the last code still works. After some refusals it does not: it has got into the wrong hands.</summary>
    bool HasCode { get; }

    /// <summary>Whether friends outside this home can come in, as far as the router has told.</summary>
    RouterAnswer Router { get; }

    /// <summary>The UDP port to open by hand when the router did not do it.</summary>
    int Port { get; }

    IReadOnlyList<Visitor> Visitors { get; }

    /// <summary>Somebody came or left, or the code ended. Called from any thread.</summary>
    event Action? Changed;

    /// <summary>Sends somebody away. They can come back only with a new code.</summary>
    Task RemoveAsync(KeyFingerprint visitor);
}

public enum RouterAnswer
{
    /// <summary>The router lets friends through.</summary>
    Open,

    /// <summary>It does not do that by itself. The player has to open <see cref="IOpenDoor.Port"/> there.</summary>
    ByHand,

    /// <summary>The provider shares one address among many. Nobody outside can come in here.</summary>
    Shared,

    /// <summary>
    /// This router lets friends through, but stands behind another one. If that is the player's too, they can open
    /// <see cref="IOpenDoor.Port"/> there. If it is the provider's or a phone's, nobody outside can come in.
    /// </summary>
    SecondRouter,
}

public enum HostError
{
    ServerDidNotStart,

    /// <summary>The server runs with another launcher.</summary>
    AlreadyPlaying,

    /// <summary>The part for encrypted connections is missing or does not work on this computer.</summary>
    NoEncryption,
}

/// <summary>Where the internet sees this home, if the router tells.</summary>
public interface IRouter
{
    Task<RouterDoor> OpenAsync(int port, CancellationToken cancellation);
}

/// <param name="Outside">The place that friends connect to. Null if nobody could tell.</param>
public sealed record RouterDoor(RouterAnswer Answer, IPEndPoint? Outside, IAsyncDisposable? Closing) : IAsyncDisposable
{
    public ValueTask DisposeAsync() => Closing?.DisposeAsync() ?? ValueTask.CompletedTask;
}
