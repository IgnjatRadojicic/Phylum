using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using Phylum.Launcher.Application.Games;
using Phylum.Launcher.Application.Setup;
using Phylum.Launcher.Desktop.Services;

namespace Phylum.Launcher.Desktop.Setup;

/// <summary>Getting ready to play. The Singleplayer page and the settings both show parts of it.</summary>
internal sealed partial class SetupViewModel(SetupService setup, GameService games, IFilePicker files) : ObservableObject
{
    public IReadOnlyList<SetupPartViewModel> Parts { get; } = [.. setup.Stages.Select(stage => new SetupPartViewModel(stage))];

    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(State))]
    [NotifyCanExecuteChangedFor(nameof(ChooseGameCommand))]
    public partial bool IsRunning { get; private set; }

    /// <summary>While the game runs, its data must stay as it is.</summary>
    [ObservableProperty]
    [NotifyCanExecuteChangedFor(nameof(ChooseGameCommand))]
    public partial bool IsLocked { get; set; }

    /// <summary>What is being done right now, for the line below the bar.</summary>
    [ObservableProperty]
    public partial string? Doing { get; private set; }

    /// <summary>The game's folder and version, or null if there is none yet.</summary>
    [ObservableProperty]
    public partial string? Game { get; private set; }

    /// <summary>What the player has to do before the setup can go on.</summary>
    [ObservableProperty]
    public partial string? Problem { get; private set; }

    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(State))]
    private partial SetupError? Error { get; set; }

    public SetupState State => IsRunning ? SetupState.Running : Error switch
    {
        null => SetupState.Ready,
        SetupError.GameNotFound => SetupState.GameMissing,
        _ => SetupState.Failed,
    };

    /// <summary>Does what is left of the setup. Safe to call at every start.</summary>
    [RelayCommand]
    public async Task RunAsync()
    {
        IsRunning = true;
        try
        {
            // Progress hands the reports to this thread in their order
            Error = await setup.RunAsync(new Progress<SetupProgress>(Show));
            Problem = Error is { } reason ? Explain(reason) : null;
            var game = await games.GetAsync();
            Game = game is null ? null : $"{game.Folder} (version {game.Version})";
        }
        finally
        {
            IsRunning = false;
        }
    }

    [RelayCommand(CanExecute = nameof(CanChooseGame))]
    private async Task ChooseGame()
    {
        if (await files.ChooseGameFolderAsync() is not { } folder)
        {
            return;
        }
        if ((await games.ChooseAsync(folder)).IsSuccess)
        {
            await RunAsync();
        }
        else
        {
            Problem = "There is no complete Darkspore in that folder. Choose the one that holds DarksporeBin and Data.";
        }
    }

    // Another game in the middle of unpacking would mix the two
    private bool CanChooseGame() => !IsRunning && !IsLocked;

    private void Show(SetupProgress progress)
    {
        Parts.Single(part => part.Stage == progress.Stage).Fraction = progress.Fraction;
        Doing = progress.Stage switch
        {
            SetupStage.FindGame => "Looking for Darkspore",
            SetupStage.UnpackGame => $"Unpacking the game, {progress.Fraction:0%}",
            SetupStage.PrepareLevels => $"Preparing the levels, {progress.Fraction:0%}",
            _ => throw new ArgumentOutOfRangeException(nameof(progress), progress, null),
        };
    }

    private static string Explain(SetupError error) => error switch
    {
        SetupError.GameNotFound => "Darkspore was not found. Install it with Steam, or choose its folder if you have it.",
        SetupError.GameDamaged => "One of Darkspore's files cannot be read. Let Steam check the game's files, then try again.",
        SetupError.CannotWrite => "The game's data could not be saved. Check that the disk has 1 GB free, then try again.",
        _ => throw new ArgumentOutOfRangeException(nameof(error), error, null),
    };
}
