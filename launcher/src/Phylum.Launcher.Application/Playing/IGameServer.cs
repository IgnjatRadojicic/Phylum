using Phylum.Launcher.Application.Common;
using Phylum.Launcher.Application.GameData;
using Phylum.Launcher.Domain.Profiles;
using System.Net;

namespace Phylum.Launcher.Application.Playing;

/// <summary>Our game server, on this computer only.</summary>
public interface IGameServer
{
    /// <summary>Returns once the game can connect. Closes a server that an earlier launcher left running.</summary>
    Task<Result<IServerSession, PlayError>> StartAsync(CancellationToken cancellation);
}

/// <summary>A server that is running. Disposing of it ends it as well, but does not tell how that went.</summary>
public interface IServerSession : IAsyncDisposable
{
    /// <summary>What players know it by, if there are several.</summary>
    string Name => "";

    /// <summary>Its place in the list of several. One that comes back after a crash has the same as before.</summary>
    int Place => 0;

    ServerPorts Ports { get; }

    /// <summary>Done when the server is gone, whether it was asked to or not.</summary>
    Task Ended { get; }

    /// <summary>Whether it still answers. One that hangs is there, but nobody can sign in.</summary>
    Task<bool> AnswersAsync(CancellationToken cancellation);

    /// <summary>Ends it by force, without saving. For one that does not answer.</summary>
    void Kill();

    /// <summary>For one guest from another computer.</summary>
    /// <param name="from">127.0.0.2 or above, and nobody else's.</param>
    IGuestLine OpenLine(IPAddress from);

    /// <summary>Tells the server to let this player in with this ticket, once.</summary>
    Task AdmitAsync(Player player, SignInTicket ticket);

    /// <summary>The player writes nothing in the chat for so long. Null: they may again. The server forgets it when it ends.</summary>
    Task MuteAsync(SaveKey save, TimeSpan? length);

    /// <summary>Something that the host says to everybody, in the chat.</summary>
    /// <param name="text">One line, not longer than <see cref="Announcement.Longest"/> bytes.</param>
    /// <exception cref="IOException">The server did not take it.</exception>
    Task SayAsync(string text);

    /// <summary>Whether the player is there or not. If they are, some of it shows only after their next sign-in.</summary>
    /// <returns>Null if the server did not answer, or could not save it. Then it has to be asked again, with the same number.</returns>
    Task<ChangeAnswer?> ChangeAsync(SaveKey save, AccountChange change, CancellationToken cancellation) => Task.FromResult<ChangeAnswer?>(null);

    /// <summary>The player goes to another computer: the server ends their level, saves them and forgets them, so that it reads their save anew.</summary>
    /// <returns>Whether that is done. False if the server did not answer.</returns>
    Task<bool> ReleaseAsync(SaveKey save, CancellationToken cancellation);

    /// <summary>Lets the server save and end, and waits for it.</summary>
    /// <returns>Whether it was still there and ended by itself, so that everything is saved.</returns>
    Task<bool> StopAsync();
}

/// <summary>Somebody who may sign in: a profile of this computer's, or a friend.</summary>
/// <param name="ShowsNewItems">Whether their game has the file for the server's new items (<see cref="INewItemsFile"/>). Only then they find any.</param>
public sealed record Player(SaveKey Save, ProfileName Name, ProfilePicture? Picture, bool ShowsNewItems = false)
{
    public static Player Of(Profile profile, bool showsNewItems = false) => new(profile.Save, profile.Name, profile.Picture, showsNewItems);
}

/// <summary>The two ports the game looks for by itself. All others it learns from the server.</summary>
public sealed record ServerPorts(int Web, int Redirector)
{
    /// <summary>All that the server takes connections on, for a friend's launcher to have the same. <see cref="Web"/> and <see cref="Redirector"/> are among them.</summary>
    public IReadOnlyList<int> Connections { get; init; } = [Web, Redirector];

    /// <summary>Where the game asks how far away the server is (UDP).</summary>
    public int Quality { get; init; }

    /// <summary>
    /// The levels' own (UDP), one for each that can run at once. The game learns from the server which one is its level's, and nobody
    /// can change that on the way. Only our hook in the game can lead it elsewhere (<see cref="MovedLevels"/>).
    /// </summary>
    public IReadOnlyList<int> Levels { get; init; } = [];

    /// <summary>Where a level's packets have to go in place of a port that another program on this computer has.</summary>
    public IReadOnlyDictionary<int, int> MovedLevels { get; init; } = new Dictionary<int, int>();

    /// <summary>Where the game has to go in place of a port that another program on this computer has.</summary>
    public IReadOnlyDictionary<int, int> Moved { get; init; } = new Dictionary<int, int>();

    /// <summary>Which port the game should use in place of which, for our hook in it.</summary>
    public IReadOnlyDictionary<int, int> Changes
    {
        get
        {
            const int gamesWeb = 80, gamesRedirector = 42127;
            return new Dictionary<int, int>(Moved) { [gamesWeb] = Place(Web), [gamesRedirector] = Place(Redirector) };

            int Place(int port) => Moved.GetValueOrDefault(port, port);
        }
    }
}
