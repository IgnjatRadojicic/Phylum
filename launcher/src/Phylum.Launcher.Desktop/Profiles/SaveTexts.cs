using System.Globalization;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Domain.Campaign;

namespace Phylum.Launcher.Desktop.Profiles;

/// <summary>How the pages speak of what is in a save.</summary>
internal static class SaveTexts
{
    public static string Of(CampaignProgress progress) => progress switch
    {
        { IsFinished: true } => "Campaign finished",
        { LevelsDone: 0, IsTutorialDone: false } => "Next: the tutorial",
        _ => $"Next level {progress.NextLevel}",
    };

    public static string Of(SaveContents contents) =>
        string.Create(CultureInfo.InvariantCulture, $"{Heroes(contents.Heroes)}, level {contents.Level}, {contents.Dna:N0} DNA. {Of(contents.Progress)}");

    public static string TimeOf(SaveBackup backup) => backup.Taken.ToLocalTime().ToString("d MMMM, HH:mm", CultureInfo.InvariantCulture);

    /// <summary>What there is less of now, such as "12 heroes, now 3".</summary>
    public static string Of(VisitLoss loss)
    {
        var (before, now) = (loss.Before.Contents, loss.Now);
        var parts = new List<string>();
        if (now.Heroes < before.Heroes)
        {
            parts.Add($"{Heroes(before.Heroes)}, now {now.Heroes}");
        }
        if (now.Level < before.Level)
        {
            parts.Add($"level {before.Level}, now {now.Level}");
        }
        if (now.Progress.LevelsDone < before.Progress.LevelsDone || (before.Progress.IsTutorialDone && !now.Progress.IsTutorialDone))
        {
            parts.Add($"\"{Of(before.Progress)}\", now \"{Of(now.Progress)}\"");
        }
        return string.Join("; ", parts);
    }

    private static string Heroes(int count) => count == 1 ? "1 hero" : $"{count} heroes";
}
