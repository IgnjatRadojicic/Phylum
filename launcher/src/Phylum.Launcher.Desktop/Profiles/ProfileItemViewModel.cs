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
    public partial bool IsRenaming { get; set; }

    [RelayCommand]
    private Task Use() => owner.UseAsync(Id);

    [RelayCommand]
    private void StartRename() => (NewName, IsRenaming) = (Name, true);

    [RelayCommand]
    private void CancelRename() => IsRenaming = false;

    [RelayCommand]
    private Task Rename() => owner.RenameAsync(Id, NewName);

    [RelayCommand]
    private Task Export() => owner.ExportAsync(Id, Name);
}
