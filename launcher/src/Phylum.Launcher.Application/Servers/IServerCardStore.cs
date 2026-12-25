using Phylum.Launcher.Domain.Servers;

namespace Phylum.Launcher.Application.Servers;

/// <summary>Keeps the card of the player's own server.</summary>
public interface IServerCardStore
{
    /// <summary>Null if there is none yet, or none that can be used.</summary>
    Task<ServerCard?> LoadAsync(CancellationToken cancellation);

    Task SaveAsync(ServerCard card, CancellationToken cancellation);
}
