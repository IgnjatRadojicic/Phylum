using Phylum.Launcher.Domain.Servers;

namespace Phylum.Launcher.Application.Servers;

/// <summary>Keeps the servers that the player has added.</summary>
public interface ISavedServerStore
{
    /// <summary>In the player's order. Empty if there are none yet.</summary>
    Task<IReadOnlyList<SavedServer>> LoadAsync(CancellationToken cancellation);

    Task SaveAsync(IReadOnlyList<SavedServer> servers, CancellationToken cancellation);
}
