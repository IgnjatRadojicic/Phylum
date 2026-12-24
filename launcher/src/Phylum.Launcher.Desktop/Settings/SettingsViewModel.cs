using CommunityToolkit.Mvvm.ComponentModel;
using Phylum.Launcher.Desktop.Shell;
using Phylum.Launcher.Infrastructure;

namespace Phylum.Launcher.Desktop.Settings;

internal sealed partial class SettingsViewModel(LauncherFolders folders) : ObservableObject, IPage
{
    public string Title => "Settings";

    public string DataFolder => folders.Data;

    /// <summary>Holds until the launcher is closed; storing settings comes with the first-time setup.</summary>
    [ObservableProperty]
    public partial bool IsAnimated { get; set; } = true;
}
