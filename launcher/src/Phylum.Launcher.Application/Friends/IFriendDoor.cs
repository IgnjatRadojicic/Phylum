using System.Net;
using Phylum.Launcher.Application.Common;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Application.Friends;

/// <summary>Lets friends on other computers onto this computer's server.</summary>
public interface IFriendDoor
{
    /// <param name="fleets">Where they can go. It may change while the door is open.</param>
    /// <param name="entry">Who may come in.</param>
    Task<Result<IOpenDoor, HostError>> OpenAsync(Profile host, RunningFleets fleets, IEntry entry, CancellationToken cancellation);
}

/// <summary>Open until it is disposed of. That sends every friend their progress first.</summary>
public interface IOpenDoor : IAsyncDisposable
{
    /// <summary>
    /// A new code. How many it is for and how long it works, the <see cref="IEntry"/> decides: one for all friends in place of the last one, or
    /// one for each player on a server with accounts.
    /// </summary>
    Task<Invitation> InviteAsync(CancellationToken cancellation = default);

    /// <summary>Under which this computer is reached from outside. Null if nobody could tell.</summary>
    IPEndPoint? Outside { get; }

    /// <summary>Whether the last code still works. After some refusals it does not: it has got into the wrong hands.</summary>
    bool HasCode { get; }

    /// <summary>Whether friends outside this home can come in, as far as the router has told.</summary>
    RouterAnswer Router { get; }

    /// <summary>The UDP port to open by hand when the router did not do it.</summary>
    int Port { get; }

    IReadOnlyList<Visitor> Visitors { get; }

    /// <summary>Who is where.</summary>
    IReadOnlyList<FleetInfo> Fleets { get; }

    /// <summary>Those who are gone, but may come back with the code they had.</summary>
    IReadOnlyList<Visitor> Away { get; }

    /// <summary>Somebody came or left, or the code ended. Called from any thread.</summary>
    event Action? Changed;

    /// <summary>Sends everybody home who plays on this server, with their progress. They can come back with the code they have.</summary>
    Task SendHomeAsync(IServerSession server);

    /// <summary>To everybody on this server, in all fleets.</summary>
    /// <returns>The names of the fleets that did not take it.</returns>
    Task<IReadOnlyList<string>> SayAsync(string text);

    /// <summary>If they are here, they write nothing in the chat for so long, from now on. Null: they may again.</summary>
    Task MuteAsync(KeyFingerprint visitor, TimeSpan? length);

    /// <summary>
    /// Sends somebody away, or no longer lets them back in if they are gone. That holds at once, and only a new code changes it. Done
    /// when they have their progress, which can take a while.
    /// </summary>
    /// <param name="why">They read it once their game is closed.</param>
    Task RemoveAsync(KeyFingerprint visitor, string? why = null);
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
