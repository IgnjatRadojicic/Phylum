using Avalonia.Media.Imaging;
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

    public ProfilePicture? Picture => profile.Picture;

    public bool IsCurrent => isCurrent;

    /// <summary>Null while there is none to show. The view then shows the profile's cell.</summary>
    [ObservableProperty]
    public partial Bitmap? Image { get; set; }

    /// <summary>Whether all pictures are shown below the profile.</summary>
    [ObservableProperty]
    public partial bool IsChoosingPicture { get; set; }

    /// <summary>Whether the earlier progress that can be brought back is shown below the profile.</summary>
    [ObservableProperty]
    public partial bool IsChoosingBackup { get; set; }

    /// <summary>Newest first.</summary>
    public required IReadOnlyList<BackupViewModel> Backups { get; init; }

    public string Progress => progress is null ? "Not played yet" : SaveTexts.Of(progress);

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
    private Task Use() => IsCurrent ? Task.CompletedTask : owner.UseAsync(Id);

    [RelayCommand]
    private void TogglePictures() => (IsChoosingPicture, IsChoosingBackup) = (!IsChoosingPicture, false);

    [RelayCommand]
    private void ToggleBackups() => (IsChoosingBackup, IsChoosingPicture) = (!IsChoosingBackup, false);

    [RelayCommand]
    private Task ChoosePicture(PictureChoice choice) => owner.ChoosePictureAsync(Id, choice.Picture);

    [RelayCommand]
    private Task RemovePicture() => owner.ChoosePictureAsync(Id, null);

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
