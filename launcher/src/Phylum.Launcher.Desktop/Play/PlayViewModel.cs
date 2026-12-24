using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using Phylum.Launcher.Desktop.Profiles;
using Phylum.Launcher.Desktop.Settings;
using Phylum.Launcher.Desktop.Setup;
using Phylum.Launcher.Desktop.Shell;

namespace Phylum.Launcher.Desktop.Play;

internal sealed partial class PlayViewModel(ProfilesViewModel profiles, SettingsViewModel settings, SetupViewModel setup) : ObservableObject, IPage
{
    public string Title => "Singleplayer";

    public ProfilesViewModel Profiles { get; } = profiles;

    public SettingsViewModel Settings { get; } = settings;

    public SetupViewModel Setup { get; } = setup;

    public string Notice { get; } = "Starting the game is not built yet";

    /// <summary>Waits for the rest of the first-time setup and the sign-in (PLAN.md, stage 7).</summary>
    [RelayCommand(CanExecute = nameof(CanPlay))]
    private void Play() => throw new NotSupportedException();

    private static bool CanPlay() => false;
}
