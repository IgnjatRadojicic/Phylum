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
public sealed record ServerPorts(int Web, int Redirector);
