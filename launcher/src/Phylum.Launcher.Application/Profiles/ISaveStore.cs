using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Application.Profiles;

/// <summary>The progress that the game server keeps, one save per account.</summary>
public interface ISaveStore
{
    Task<IReadOnlyList<SaveSummary>> ListAsync(CancellationToken cancellation);

    /// <summary>Null if the profile has not been played yet.</summary>
    Task<byte[]?> ReadAsync(SaveKey save, CancellationToken cancellation);

    Task WriteAsync(SaveKey save, byte[] content, CancellationToken cancellation);
}

/// <param name="PlayerName">The name inside the save, as the player once typed it.</param>
public sealed record SaveSummary(SaveKey Key, string PlayerName);
