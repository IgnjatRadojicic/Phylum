using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using Phylum.Launcher.Application.Profiles;

namespace Phylum.Launcher.Desktop.Profiles;

/// <summary>An earlier state of a profile's progress that can be brought back.</summary>
internal sealed partial class BackupViewModel(SaveBackup backup, Func<Task> restore) : ObservableObject
{
    public string Title => backup.Reason switch
    {
        BackupReason.BeforeVisit => $"Before the visit on {SaveTexts.TimeOf(backup)}",
        BackupReason.BeforeRestore => $"Before the restore on {SaveTexts.TimeOf(backup)}",
        _ => throw new InvalidOperationException($"No text for {backup.Reason}."),
    };

    public string Contents => SaveTexts.Of(backup.Contents);

    /// <summary>Asking whether the player means it.</summary>
    [ObservableProperty]
    public partial bool IsAsking { get; private set; }

    [RelayCommand]
    private void Ask() => IsAsking = true;

    [RelayCommand]
    private void Cancel() => IsAsking = false;

    [RelayCommand]
    private Task Restore() => restore();
}
