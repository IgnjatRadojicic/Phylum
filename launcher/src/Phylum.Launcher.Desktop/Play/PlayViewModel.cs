using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Desktop.Profiles;
using Phylum.Launcher.Desktop.Settings;
using Phylum.Launcher.Desktop.Setup;
using Phylum.Launcher.Desktop.Shell;

namespace Phylum.Launcher.Desktop.Play;

internal sealed partial class PlayViewModel : ObservableObject, IPage
{
    private readonly PlayService _service;
    private readonly ProfileService _profileService;
    private readonly InUse _inUse;

    public PlayViewModel(PlayService service, ProfileService profileService, ProfilesViewModel profiles, SettingsViewModel settings, SetupViewModel setup, InUse inUse)
    {
        _service = service;
        _profileService = profileService;
        _inUse = inUse;
        Profiles = profiles;
        Settings = settings;
        Setup = setup;
        profiles.PropertyChanged += (_, change) =>
        {
            if (change.PropertyName == nameof(ProfilesViewModel.Current))
            {
                PlayCommand.NotifyCanExecuteChanged();
            }
        };
    }

    public string Title => "Singleplayer";

    public ProfilesViewModel Profiles { get; }

    public SettingsViewModel Settings { get; }

    public SetupViewModel Setup { get; }

    /// <summary>What is going on, or what went wrong the last time.</summary>
    [ObservableProperty]
    public partial string? Notice { get; private set; }

    [ObservableProperty]
    public partial bool IsProblem { get; private set; }

    /// <summary>The player wants to see all that can be done with profiles.</summary>
    public event Action? ProfilesWanted;

    [RelayCommand]
    private void ManageProfiles() => ProfilesWanted?.Invoke();

    /// <summary>Runs until the game is closed and everything is saved. The command cannot be used again before that.</summary>
    [RelayCommand(CanExecute = nameof(CanPlay))]
    private async Task Play()
    {
        if ((await _profileService.GetAsync()).Current is not { } profile)
        {
            return;
        }
        IsProblem = false;
        using var use = _inUse.Enter();
        var isOver = false;
        try
        {
            // Progress hands the reports to this thread in their order
            var error = await _service.PlayAsync(profile, new Progress<PlayStage>(Show));
            isOver = true;
            IsProblem = error is not null;
            Notice = error is { } reason ? Explain(reason) : null;
        }
        catch
        {
            isOver = true;
            Notice = null;  // The window shows the fault itself
            throw;
        }
        await Profiles.RefreshAsync();

        // The last reports can come after the end, and must not cover how it went
        void Show(PlayStage stage)
        {
            if (!isOver)
            {
                Notice = Describe(stage);
            }
        }
    }

    // There is no profile while the launcher still starts, and no data for the server before the setup is through
    private bool CanPlay() => Profiles.Current is not null && Setup.State == SetupState.Ready;

    private static string Describe(PlayStage stage) => stage switch
    {
        PlayStage.StartingServer or PlayStage.StartingGame => "Starting the game",
        PlayStage.Playing => "The game is running",
        PlayStage.Saving => "Saving your progress",
        _ => throw new ArgumentOutOfRangeException(nameof(stage), stage, null),
    };

    private static string Explain(PlayError error) => error switch
    {
        PlayError.GameNotFound => "Darkspore is no longer in its folder. Restart the launcher to look for it again.",
        PlayError.AlreadyPlaying => "Your progress is in use right now: by a visit to a friend, or by another Phylum on this computer. End that first.",
        PlayError.ProgramsMissing => "Some of Phylum's own files are missing. Install Phylum again.",
        PlayError.ServerDidNotStart => "The game server did not start. Try again, or restart the computer.",
        PlayError.ServerBroke => "The game server stopped unexpectedly. The last minutes of progress may be missing.",
        PlayError.ProtonMissing => "Darkspore needs Proton on Linux. Install \"Proton Experimental\" in Steam, under Tools.",
        PlayError.GameDidNotStart => "Darkspore did not start. Try again, or let Steam check the game's files.",
        PlayError.GameIsOpen => "Darkspore is still open from before. Close it, then try again.",
        PlayError.OtherGameVersion => "Phylum does not know this version of Darkspore. It works with the one from Steam.",
        _ => throw new ArgumentOutOfRangeException(nameof(error), error, null),
    };
}
