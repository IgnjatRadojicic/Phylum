using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using Phylum.Launcher.Domain.Campaign;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Desktop.Profiles;

/// <summary>One profile in the list.</summary>
internal sealed partial class ProfileItemViewModel(Profile profile, CampaignProgress? progress, bool isCurrent, ProfilesViewModel owner)
    : ObservableObject
{
    public ProfileId Id => profile.Id;

    public string Name => profile.Name.Value;

    public bool IsCurrent => isCurrent;

    public string Progress => progress switch
    {
        null => "Not played yet",
        { IsFinished: true } => "Campaign finished",
        { LevelsDone: 0, IsTutorialDone: false } => "Next: the tutorial",
        _ => $"Next level {progress.NextLevel}",
    };

    [ObservableProperty]
    public partial string NewName { get; set; } = profile.Name.Value;

    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(IsIdle))]
    public partial bool IsRenaming { get; set; }

    /// <summary>Asking whether the exported file shall have a password.</summary>
    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(IsIdle))]
    public partial bool IsExporting { get; set; }

    /// <summary>Asking whether the player means it.</summary>
    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(IsIdle))]
    public partial bool IsDeleting { get; set; }

    [ObservableProperty]
    public partial string ExportPassword { get; set; } = "";

    public bool IsIdle => !IsRenaming && !IsExporting && !IsDeleting;

    [RelayCommand]
    private Task Use() => owner.UseAsync(Id);

    [RelayCommand]
    private void StartRename() => (NewName, IsRenaming) = (Name, true);

    [RelayCommand]
    private void CancelRename() => IsRenaming = false;

    [RelayCommand]
    private Task Rename() => owner.RenameAsync(Id, NewName);

    [RelayCommand]
    private void StartDelete() => IsDeleting = true;

    [RelayCommand]
    private void CancelDelete() => IsDeleting = false;

    [RelayCommand]
    private Task Delete() => owner.DeleteAsync(Id);

    [RelayCommand]
    private void StartExport() => (ExportPassword, IsExporting) = ("", true);

    [RelayCommand]
    private void CancelExport() => (ExportPassword, IsExporting) = ("", false);

    [RelayCommand]
    private async Task Export()
    {
        if (await owner.ExportAsync(Id, Name, ExportPassword))
        {
            CancelExport();
        }
    }
}
