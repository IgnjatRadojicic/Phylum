using Phylum.Launcher.Application.Common;
using Phylum.Launcher.Application.Settings;
using Phylum.Launcher.Domain.Games;

namespace Phylum.Launcher.Application.Games;

/// <summary>Finds the player's Darkspore and remembers where it is.</summary>
public sealed class GameService(IGameFolders folders, ISettingsStore settings)
{
    /// <summary>The remembered game, or null if there is none or it is gone.</summary>
    public async Task<GameInstallation?> GetAsync(CancellationToken cancellation = default) =>
        (await settings.LoadAsync(cancellation)).GameFolder is { } folder ? await folders.ReadAsync(folder, cancellation) : null;

    /// <summary>Looks in the usual places and remembers the first game there.</summary>
    public async Task<Result<GameInstallation, GameError>> FindAsync(CancellationToken cancellation = default)
    {
        foreach (var folder in await folders.SuggestAsync(cancellation))
        {
            if (await folders.ReadAsync(folder, cancellation) is { } game)
            {
                return await RememberAsync(game, cancellation);
            }
        }
        return GameError.NotFound;
    }

    /// <summary>Takes the folder the player points at. One folder too deep, such as DarksporeBin, is fine as well.</summary>
    public async Task<Result<GameInstallation, GameError>> ChooseAsync(string folder, CancellationToken cancellation = default)
    {
        var game = await folders.ReadAsync(folder, cancellation);
        if (game is null && Path.GetDirectoryName(Path.TrimEndingDirectorySeparator(folder)) is { Length: > 0 } above)
        {
            game = await folders.ReadAsync(above, cancellation);
        }
        return game is null ? GameError.NotTheGame : await RememberAsync(game, cancellation);
    }

    private async Task<GameInstallation> RememberAsync(GameInstallation game, CancellationToken cancellation)
    {
        var known = await settings.LoadAsync(cancellation);
        await settings.SaveAsync(known with { GameFolder = game.Folder }, cancellation);
        return game;
    }
}
