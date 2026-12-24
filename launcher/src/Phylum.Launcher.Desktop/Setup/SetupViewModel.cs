using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using Phylum.Launcher.Application.Games;
using Phylum.Launcher.Application.Setup;
using Phylum.Launcher.Desktop.Services;

namespace Phylum.Launcher.Desktop.Setup;

/// <summary>Getting ready to play. The Play page and the settings both show parts of it.</summary>
internal sealed partial class SetupViewModel(SetupService setup, GameService games, IFilePicker files) : ObservableObject
{
    /// <summary>The game's folder and version, or null if there is none yet.</summary>
    [ObservableProperty]
    public partial string? Game { get; private set; }

    /// <summary>What the player has to do before the setup can go on.</summary>
    [ObservableProperty]
    public partial string? Problem { get; private set; }

    [ObservableProperty]
    public partial bool IsGameMissing { get; private set; }

    /// <summary>Does what is left of the setup. Safe to call at every start.</summary>
    [RelayCommand]
    public async Task RunAsync()
    {
        // The only step so far takes no time worth showing. The bar comes with unpacking.
        var error = await setup.RunAsync(new Progress<SetupProgress>());
        var game = await games.GetAsync();
        Game = game is null ? null : $"{game.Folder} (version {game.Version})";
        IsGameMissing = game is null;
        Problem = error is { } reason ? Explain(reason) : null;
    }

    [RelayCommand]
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

    private static string Explain(SetupError error) => error switch
    {
        SetupError.GameNotFound => "Darkspore was not found. Install it with Steam, or choose its folder if you have it.",
        _ => throw new ArgumentOutOfRangeException(nameof(error), error, null),
    };
}
