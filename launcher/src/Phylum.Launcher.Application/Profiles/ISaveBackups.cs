using Phylum.Launcher.Domain.Campaign;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Application.Profiles;

/// <summary>Copies of a player's progress from before something else took its place.</summary>
public interface ISaveBackups
{
    /// <summary>The newest first.</summary>
    Task<IReadOnlyList<SaveBackup>> ListAsync(SaveKey save, CancellationToken cancellation);

    /// <summary>What the player has now. Null if there is nothing, or it is damaged.</summary>
    Task<SaveContents?> ReadNowAsync(SaveKey save, CancellationToken cancellation);

    /// <summary>Keeps what is there now as a backup of its own first.</summary>
    /// <returns>Why not, or null.</returns>
    Task<RestoreError?> RestoreAsync(SaveKey save, SaveBackup backup, CancellationToken cancellation);
}

public enum BackupReason
{
    BeforeVisit,
    BeforeRestore,
}

public enum RestoreError
{
    /// <summary>A game, a visit or an open server uses the progress.</summary>
    AlreadyPlaying,

    /// <summary>The copy is gone or damaged.</summary>
    NotThere,
}

/// <param name="Id">Only for finding it again.</param>
public sealed record SaveBackup(string Id, DateTimeOffset Taken, BackupReason Reason, SaveContents Contents);

/// <summary>What a player would miss.</summary>
public sealed record SaveContents(int Heroes, int Level, int Dna, CampaignProgress Progress);

/// <summary>A visit took something away. The host's server decides what happens there, and nothing here can check it.</summary>
public sealed record VisitLoss(SaveBackup Before, SaveContents Now);
