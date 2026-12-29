using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Desktop.Guide;
using Phylum.Launcher.Desktop.Multiplayer;
using Phylum.Launcher.Desktop.Play;
using Phylum.Launcher.Desktop.Profiles;
using Phylum.Launcher.Desktop.Settings;
using Phylum.Launcher.Desktop.Setup;
using Phylum.Launcher.Desktop.Updates;

namespace Phylum.Launcher.Desktop.Shell;

/// <summary>One entry of the menu on the left.</summary>
internal interface IPage
{
    string Title { get; }
}

internal sealed partial class MainViewModel : ObservableObject
{
    private readonly ProfilesViewModel _profiles;
    private readonly SetupViewModel _setup;
    private readonly ServerRunner _server;
    private readonly GuideViewModel _guide;

    public MainViewModel(PlayViewModel play, MultiplayerViewModel multiplayer, ProfilesViewModel profiles, SettingsViewModel settings, SetupViewModel setup, GuideViewModel guide, UpdatesViewModel updates, ServerRunner server)
    {
        _profiles = profiles;
        _setup = setup;
        _server = server;
        Settings = settings;
        Play = play;
        Updates = updates;
        Multiplayer = multiplayer;
        _guide = guide;
        Pages = [play, multiplayer, profiles, guide, settings];
        CurrentPage = play;
        setup.PropertyChanged += (_, change) =>
        {
            if (change.PropertyName == nameof(SetupViewModel.Game))
            {
                profiles.LoadPicturesCommand.Execute(null);  // The setup is through, and has written them
            }
            if (change.PropertyName == nameof(SetupViewModel.State))
            {
                play.PlayCommand.NotifyCanExecuteChanged();
                multiplayer.Host.Door.OpenCommand.NotifyCanExecuteChanged();
                multiplayer.Join.JoinCommand.NotifyCanExecuteChanged();
            }
        };
        multiplayer.Host.Door.PropertyChanged += (_, change) =>
        {
            if (change.PropertyName == nameof(DoorViewModel.IsOpen) && !multiplayer.Host.Door.IsOpen)
            {
                IsAskingToQuit = false;  // There is nobody left to send home
            }
        };
    }

    public IReadOnlyList<IPage> Pages { get; }

    public SettingsViewModel Settings { get; }

    public PlayViewModel Play { get; }

    public UpdatesViewModel Updates { get; }

    public MultiplayerViewModel Multiplayer { get; }

    public string Version { get; } = $"Version {typeof(MainViewModel).Assembly.GetName().Version?.ToString(3)}";

    [ObservableProperty]
    public partial IPage CurrentPage { get; set; }

    partial void OnCurrentPageChanged(IPage value)
    {
        if (value == _guide)
        {
            _guide.LoadCommand.Execute(null);
        }
    }

    [ObservableProperty]
    public partial string? Fault { get; set; }

    [RelayCommand]
    private async Task Load()
    {
        // First and beside the rest: if something below fails, an update may be what repairs it
        // As its button does, so that the two never run side by side
        var checking = Updates.CheckCommand.CanExecute(null) ? Updates.CheckCommand.ExecuteAsync(null) : Task.CompletedTask;
        await Settings.LoadAsync();
        await _profiles.LoadAsync();
        await Multiplayer.Servers.LoadAsync();
        await _profiles.LoadPicturesAsync();
        await _setup.RunAsync();
        await checking;
    }

    /// <summary>A game, a visit or friends on the server: ending now would cost progress.</summary>
    public bool HasToSave => Multiplayer.Host.Door.IsNeeded || Play.PlayCommand.IsRunning || Multiplayer.Join.JoinCommand.IsRunning;

    /// <summary>The computer is about to shut down. Everybody gets their progress, as if all of it was closed in order.</summary>
    public async Task SaveNowAsync()
    {
        var visit = Multiplayer.Join.JoinCommand.IsRunning ? Multiplayer.Join.JoinCommand.ExecutionTask! : Task.CompletedTask;
        Multiplayer.Join.JoinCancelCommand.Execute(null);
        // Whatever goes wrong there, the own progress still has to be saved
        await Task.WhenAll(visit, Multiplayer.Host.Door.CloseAsync()).ConfigureAwait(ConfigureAwaitOptions.ContinueOnCapturedContext | ConfigureAwaitOptions.SuppressThrowing);
        await _server.SaveNowAsync();
    }

    /// <summary>Asking whether to close the server as well, because friends would be sent home.</summary>
    [ObservableProperty]
    public partial bool IsAskingToQuit { get; set; }

    /// <summary>The player wants to go, and the server is closed.</summary>
    public event Action? ReadyToQuit;

    /// <summary>Only leads to the page: what opening means is to be read there first.</summary>
    [RelayCommand]
    private async Task OpenToFriends()
    {
        CurrentPage = Multiplayer;
        await Multiplayer.OpenHostAsync();
    }

    /// <summary>From the page of the own server: the Singleplayer page shows how the start goes.</summary>
    [RelayCommand]
    private void PlayHere()
    {
        CurrentPage = Play;
        if (Play.PlayCommand.CanExecute(null))
        {
            Play.PlayCommand.Execute(null);
        }
    }

    [RelayCommand]
    private async Task Quit()
    {
        IsAskingToQuit = false;
        await Multiplayer.Host.Door.CloseAsync();
        ReadyToQuit?.Invoke();
    }

    [RelayCommand]
    private void Stay() => IsAskingToQuit = false;

    [RelayCommand]
    private void Dismiss() => Fault = null;
}
