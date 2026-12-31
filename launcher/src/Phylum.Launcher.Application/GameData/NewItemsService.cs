using Phylum.Launcher.Application.Games;
using Phylum.Launcher.Application.Settings;
using Phylum.Launcher.Application.Setup;

namespace Phylum.Launcher.Application.GameData;

/// <summary>Keeps the file for the new items as the player wants it. The game can be played without it, so nothing here stops the setup.</summary>
public sealed class NewItemsService(INewItemsFile file, GameService games, ISettingsStore settings) : ISetupStep
{
    public SetupStage Stage => SetupStage.AddNewItems;

    /// <summary>Whether the player's game shows the new items.</summary>
    public async Task<bool> AreShownAsync(CancellationToken cancellation = default) =>
        await games.GetAsync(cancellation) is { } game && await file.IsWrittenAsync(game, cancellation);

    /// <summary>Remembers what the player wants, and does it at once.</summary>
    /// <returns>False if it has to wait, such as until the game is closed. The next start of the launcher tries again.</returns>
    public async Task<bool> WantAsync(bool wanted, CancellationToken cancellation = default)
    {
        await settings.ChangeAsync(known => known with { HasNewItems = wanted }, cancellation);
        return await ApplyAsync(cancellation);
    }

    public async Task<bool> IsDoneAsync(CancellationToken cancellation) => await games.GetAsync(cancellation) is not { } game
        || ((await settings.LoadAsync(cancellation)).HasNewItems ? await file.IsWrittenAsync(game, cancellation) : !await file.IsThereAsync(game, cancellation));

    public async Task<SetupError?> RunAsync(IProgress<double> progress, CancellationToken cancellation)
    {
        await ApplyAsync(cancellation);
        return null;
    }

    private async Task<bool> ApplyAsync(CancellationToken cancellation) => await games.GetAsync(cancellation) is { } game
        && await ((await settings.LoadAsync(cancellation)).HasNewItems ? file.WriteAsync(game, cancellation) : file.RemoveAsync(game, cancellation));
}
