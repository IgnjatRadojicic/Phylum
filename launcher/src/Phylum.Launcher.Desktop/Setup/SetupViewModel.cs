using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using Phylum.Launcher.Application.GameData;
using Phylum.Launcher.Application.Games;
using Phylum.Launcher.Application.Setup;
using Phylum.Launcher.Desktop.Services;

namespace Phylum.Launcher.Desktop.Setup;

/// <summary>Getting ready to play. The Singleplayer page and the settings both show parts of it.</summary>
internal sealed partial class SetupViewModel(SetupService setup, GameService games, NewItemsService newItems, IFilePicker files, ILinkOpener links) : ObservableObject
{
    /// <summary>Opens Steam's own window for installing the free demo, which is the whole game.</summary>
    private static readonly Uri InstallWithSteam = new("steam://install/102830");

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

    /// <summary>Where the effects of the new items come from.</summary>
    [ObservableProperty]
    public partial string? Looks { get; private set; }

    /// <summary>What the player has to do before the setup can go on.</summary>
    [ObservableProperty]
    public partial string? Problem { get; private set; }

    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(State))]
    private partial SetupError? Error { get; set; }

    /// <summary>Whether a setup has come to its end. Before that nothing is known to be ready.</summary>
    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(State))]
    private partial bool IsChecked { get; set; }

    public SetupState State => IsRunning || !IsChecked ? SetupState.Running : Error switch
    {
        null => SetupState.Ready,
        SetupError.GameNotFound or SetupError.OnlyLaterGame => SetupState.GameMissing,
        _ => SetupState.Failed,
    };

    /// <summary>Does what is left of the setup. Safe to call at every start.</summary>
    [RelayCommand]
    public async Task RunAsync()
    {
        if (IsRunning)
        {
            return;  // Asked for from two places
        }
        IsRunning = true;
        try
        {
            // Progress hands the reports to this thread in their order
            Error = await setup.RunAsync(new Progress<SetupProgress>(Show));
            Problem = Error is { } reason ? Explain(reason) : null;
            var game = await games.GetAsync();
            Game = game is null ? null : $"{game.Folder} (version {game.Version})";
            Looks = await games.GetLaterAsync() is { } later
                ? game is not null && await newItems.AreShownAsync(game) ? $"EA's own, from {later.Folder} (version {later.Version})"
                    : $"Similar ones from your Darkspore. EA's own could not be taken from {later.Folder} (version {later.Version})"
                : "Similar ones from your Darkspore. If you have version 5.3.0.127 as well, choose its folder to get EA's own";
        }
        catch
        {
            Error = SetupError.Unexpected;
            Problem = Explain(SetupError.Unexpected);
            throw;  // The window shows the fault itself, and the log has it
        }
        finally
        {
            IsChecked = true;
            IsRunning = false;
        }
    }

    /// <summary>Leaves the download to Steam, and goes on with the setup once the game is there.</summary>
    [RelayCommand]
    private async Task GetGame(CancellationToken cancellation)
    {
        if (!await links.OpenAsync(InstallWithSteam))
        {
            Problem = "Steam could not be opened. Install it from store.steampowered.com, then try again.";
            return;
        }
        Problem = "Install Darkspore in the Steam window. The setup goes on by itself after that.";
        while (State == SetupState.GameMissing)
        {
            await Task.Delay(TimeSpan.FromSeconds(3), cancellation);
            if (State == SetupState.GameMissing && (await games.FindAsync(cancellation)).IsSuccess)
            {
                await RunAsync();
            }
        }
    }

    [RelayCommand(CanExecute = nameof(CanChooseGame))]
    private async Task ChooseGame()
    {
        if (await files.ChooseGameFolderAsync() is not { } folder || !CanChooseGame())  // A setup may have begun meanwhile
        {
            return;
        }
        var chosen = await games.ChooseAsync(folder);
        if (chosen.IsSuccess || chosen.Error == GameError.LaterGame)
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
            SetupStage.AddNewItems => "Adding the new items",
            SetupStage.PackForHost => $"Packing the files for your server, {progress.Fraction:0%}",
            _ => throw new ArgumentOutOfRangeException(nameof(progress), progress, null),
        };
    }

    private static string Explain(SetupError error) => error switch
    {
        SetupError.GameNotFound => "Darkspore was not found. Its demo on Steam is free and holds the whole game (6 GB).",
        SetupError.OnlyLaterGame => "Your Darkspore is a newer version, and Phylum cannot play with it. Get the free demo from Steam as well (6 GB). It holds the whole game.",
        SetupError.GameDamaged => "One of Darkspore's files cannot be read. Let Steam check the game's files, then try again.",
        SetupError.CannotWrite => "The game's data could not be saved. Check that the disk has 1 GB free, then try again.",
        SetupError.Unexpected => "Something unexpected went wrong. Try again. If it stays, Settings has a file for a bug report.",
        _ => throw new ArgumentOutOfRangeException(nameof(error), error, null),
    };
}
