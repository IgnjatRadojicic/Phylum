using CommunityToolkit.Mvvm.ComponentModel;
using Phylum.Launcher.Desktop.Setup;
using Phylum.Launcher.Desktop.Shell;
using Phylum.Launcher.Infrastructure;

namespace Phylum.Launcher.Desktop.Settings;

internal sealed partial class SettingsViewModel(LauncherFolders folders, SetupViewModel setup) : ObservableObject, IPage
{
    public string Title => "Settings";

    public SetupViewModel Setup { get; } = setup;

    public string DataFolder => folders.Data;

    /// <summary>Holds until the launcher is closed; remembering it comes with the remaining settings.</summary>
    [ObservableProperty]
    public partial bool IsAnimated { get; set; } = true;
}
