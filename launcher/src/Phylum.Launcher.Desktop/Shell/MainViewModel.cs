using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using Phylum.Launcher.Desktop.Play;
using Phylum.Launcher.Desktop.Profiles;
using Phylum.Launcher.Desktop.Settings;

namespace Phylum.Launcher.Desktop.Shell;

/// <summary>One entry of the menu on the left.</summary>
internal interface IPage
{
    string Title { get; }
}

internal sealed partial class MainViewModel : ObservableObject
{
    private readonly ProfilesViewModel _profiles;

    public MainViewModel(PlayViewModel play, ProfilesViewModel profiles, SettingsViewModel settings)
    {
        _profiles = profiles;
        Settings = settings;
        Pages = [play, profiles, settings];
        CurrentPage = play;
    }

    public IReadOnlyList<IPage> Pages { get; }

    public SettingsViewModel Settings { get; }

    public string Version { get; } = $"Version {typeof(MainViewModel).Assembly.GetName().Version?.ToString(3)}";

    [ObservableProperty]
    public partial IPage CurrentPage { get; set; }

    [ObservableProperty]
    public partial string? Fault { get; set; }

    [RelayCommand]
    private Task Load() => _profiles.LoadAsync();

    [RelayCommand]
    private void Dismiss() => Fault = null;
}
