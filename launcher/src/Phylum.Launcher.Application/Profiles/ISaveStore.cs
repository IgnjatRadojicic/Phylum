using Phylum.Launcher.Domain.Campaign;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Application.Profiles;

/// <summary>The progress that the game server keeps, one save per account.</summary>
public interface ISaveStore
{
    Task<IReadOnlyList<SaveSummary>> ListAsync(CancellationToken cancellation);

    /// <summary>The save without its password, or null if the profile has not been played yet.</summary>
    Task<byte[]?> ReadAsync(SaveKey save, CancellationToken cancellation);

    Task WriteAsync(SaveKey save, byte[] content, CancellationToken cancellation);

    /// <summary>Puts a copy of what is there now beside those from before visits. Nothing if there is no save.</summary>
    Task KeepCopyAsync(SaveKey save, CancellationToken cancellation);

    /// <summary>The looks of the changed heroes in this save, as far as their pictures are here.</summary>
    Task<IReadOnlyList<HeroLook>> ReadLooksAsync(byte[] save, CancellationToken cancellation);

    /// <summary>
    /// Stores the looks that came with a save from another computer. Heroes without one get their original look: a picture
    /// that is missing here would keep the game at the login.
    /// </summary>
    /// <returns>The save as it has to be here. The very same if it was right already.</returns>
    Task<byte[]> TakeLooksAsync(byte[] save, IReadOnlyList<HeroLook> looks, CancellationToken cancellation);

    /// <summary>Keeps a game, a visit and an open server away from all saves until it is disposed of.</summary>
    /// <returns>Null if one of them has the saves now.</returns>
    Task<IDisposable?> HoldAsync(CancellationToken cancellation);

    /// <summary>Gone for good, with the copies from before visits. No error if there is none.</summary>
    Task DeleteAsync(SaveKey save, CancellationToken cancellation);
}

/// <param name="PlayerName">The name inside the save, as the player once typed it.</param>
/// <param name="Picture">Null for the game's picture 0 as well: every player has that one who never chose.</param>
public sealed record SaveSummary(SaveKey Key, string PlayerName, CampaignProgress Progress, ProfilePicture? Picture = null);
