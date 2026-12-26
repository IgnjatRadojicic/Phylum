using Phylum.Launcher.Domain.Campaign;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Application.Profiles;

/// <summary>Brings back a player's progress from before a visit to a friend.</summary>
public sealed class RestoreService(ISaveBackups backups)
{
    /// <summary>The newest first. Empty if there is none.</summary>
    public Task<IReadOnlyList<SaveBackup>> ListAsync(Profile profile, CancellationToken cancellation = default) => backups.ListAsync(profile.Save, cancellation);

    /// <summary>Everything since that copy is gone then. What is there now is kept as a backup, so this can be undone too.</summary>
    /// <returns>Why not, or null.</returns>
    public Task<RestoreError?> RestoreAsync(Profile profile, SaveBackup backup, CancellationToken cancellation = default) => backups.RestoreAsync(profile.Save, backup, cancellation);

    /// <summary>
    /// What a visit took away: heroes, levels or campaign. Less DNA alone is no loss, since players spend it.
    /// </summary>
    /// <param name="since">When the visit began. Null comes back if nothing was stored after that.</param>
    public async Task<VisitLoss?> FindLossAsync(Profile profile, DateTimeOffset since, CancellationToken cancellation = default)
    {
        var before = (await backups.ListAsync(profile.Save, cancellation)).LastOrDefault(backup => backup.Reason == BackupReason.BeforeVisit && backup.Taken >= since);
        if (before is null)
        {
            return null;
        }
        var now = await backups.ReadNowAsync(profile.Save, cancellation) ?? new SaveContents(0, 0, 0, new CampaignProgress(IsTutorialDone: false, 0));
        return now.Heroes < before.Contents.Heroes || now.Level < before.Contents.Level || now.Progress.LevelsDone < before.Contents.Progress.LevelsDone
            || (before.Contents.Progress.IsTutorialDone && !now.Progress.IsTutorialDone) ? new VisitLoss(before, now) : null;
    }
}
