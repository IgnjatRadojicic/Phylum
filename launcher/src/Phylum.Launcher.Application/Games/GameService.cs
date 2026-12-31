using Phylum.Launcher.Application.Common;
using Phylum.Launcher.Application.Settings;
using Phylum.Launcher.Domain.Games;

namespace Phylum.Launcher.Application.Games;

/// <summary>Finds the player's Darkspore and remembers where it is.</summary>
public sealed class GameService(IGameFolders folders, ISettingsStore settings)
{
    /// <summary>The remembered game, or null if there is none or it is gone.</summary>
    public async Task<GameInstallation?> GetAsync(CancellationToken cancellation = default) =>
        (await settings.LoadAsync(cancellation)).GameFolder is { } folder && await folders.ReadAsync(folder, cancellation) is { IsLater: false } game ? game : null;

    /// <summary>The remembered later game, or null.</summary>
    public async Task<GameInstallation?> GetLaterAsync(CancellationToken cancellation = default) =>
        (await settings.LoadAsync(cancellation)).LaterGameFolder is { } folder && await folders.ReadAsync(folder, cancellation) is { IsLater: true } later ? later : null;

    /// <summary>Remembers the first later game in the usual places, if none is known yet.</summary>
    public async Task FindLaterAsync(CancellationToken cancellation = default)
    {
        if (await GetLaterAsync(cancellation) is not null)
        {
            return;
        }
        // An older launcher may have taken it for the game to play with
        var known = (await settings.LoadAsync(cancellation)).GameFolder is { } folder ? new[] { folder } : [];
        if (await FirstAsync([.. known, .. await folders.SuggestForLaterAsync(cancellation)], isLater: true, cancellation) is { } later)
        {
            await RememberAsync(later, cancellation);
        }
    }

    /// <summary>Looks in the usual places and remembers the first game there that Phylum can play with.</summary>
    public async Task<Result<GameInstallation, GameError>> FindAsync(CancellationToken cancellation = default)
    {
        await FindLaterAsync(cancellation);
        if (await FirstAsync(await folders.SuggestAsync(cancellation), isLater: false, cancellation) is { } game)
        {
            return await RememberAsync(game, cancellation);
        }
        return await GetLaterAsync(cancellation) is null ? GameError.NotFound : GameError.LaterGame;
    }

    private async Task<GameInstallation?> FirstAsync(IReadOnlyList<string> places, bool isLater, CancellationToken cancellation)
    {
        foreach (var folder in places)
        {
            if (await folders.ReadAsync(folder, cancellation) is { } game && game.IsLater == isLater)
            {
                return game;
            }
        }
        return null;
    }

    /// <summary>Takes the folder the player points at. One folder too deep, such as DarksporeBin, is fine as well.</summary>
    public async Task<Result<GameInstallation, GameError>> ChooseAsync(string folder, CancellationToken cancellation = default)
    {
        var game = await folders.ReadAsync(folder, cancellation);
        if (game is null && Path.GetDirectoryName(Path.TrimEndingDirectorySeparator(folder)) is { Length: > 0 } above)
        {
            game = await folders.ReadAsync(above, cancellation);
        }
        if (game is null)
        {
            return GameError.NotTheGame;
        }
        await RememberAsync(game, cancellation);
        return game.IsLater ? GameError.LaterGame : game;
    }

    private async Task<GameInstallation> RememberAsync(GameInstallation game, CancellationToken cancellation)
    {
        await settings.ChangeAsync(known => game.IsLater ? known with { LaterGameFolder = game.Folder } : known with { GameFolder = game.Folder }, cancellation);
        return game;
    }
}
