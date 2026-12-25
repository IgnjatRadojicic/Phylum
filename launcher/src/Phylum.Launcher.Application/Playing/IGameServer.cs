using Phylum.Launcher.Application.Common;
using Phylum.Launcher.Domain.Profiles;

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
    ServerPorts Ports { get; }

    /// <summary>Tells the server to let this profile in with this ticket, once.</summary>
    Task AdmitAsync(Profile profile, SignInTicket ticket);

    /// <summary>Lets the server save and end, and waits for it.</summary>
    /// <returns>Whether it was still there and ended by itself, so that everything is saved.</returns>
    Task<bool> StopAsync();
}

/// <summary>The two ports the game looks for by itself. All others it learns from the server.</summary>
public sealed record ServerPorts(int Web, int Redirector)
{
    /// <summary>All that the server takes connections on, for a friend's launcher to have the same. <see cref="Web"/> and <see cref="Redirector"/> are among them.</summary>
    public IReadOnlyList<int> Connections { get; init; } = [Web, Redirector];

    /// <summary>Where the game asks how far away the server is (UDP).</summary>
    public int Quality { get; init; }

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
