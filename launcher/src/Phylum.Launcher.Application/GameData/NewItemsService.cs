using Phylum.Launcher.Application.Games;
using Phylum.Launcher.Application.Setup;
using Phylum.Launcher.Domain.Games;

namespace Phylum.Launcher.Application.GameData;

/// <summary>Makes what the player's game needs to show the new items. It can be played without, so nothing here stops the setup.</summary>
public sealed class NewItemsService(INewItemsFile file, GameService games) : ISetupStep
{
    public SetupStage Stage => SetupStage.AddNewItems;

    /// <summary>Whether this game can show the new items.</summary>
    public async Task<bool> AreShownAsync(GameInstallation game, CancellationToken cancellation = default) =>
        await file.IsWrittenAsync(game, await games.GetLaterAsync(cancellation), cancellation);

    /// <summary>The same before a game starts. What does not fit any more, such as after Steam has repaired a file, is made again first.</summary>
    public async Task<bool> PrepareAsync(GameInstallation game, CancellationToken cancellation = default) =>
        await AreShownAsync(game, cancellation) || await file.WriteAsync(game, await games.GetLaterAsync(cancellation), cancellation);

    public async Task<bool> IsDoneAsync(CancellationToken cancellation)
    {
        await games.FindLaterAsync(cancellation);
        return await games.GetAsync(cancellation) is not { } game || await AreShownAsync(game, cancellation);
    }

    public async Task<SetupError?> RunAsync(IProgress<double> progress, CancellationToken cancellation)
    {
        if (await games.GetAsync(cancellation) is { } game)
        {
            await file.WriteAsync(game, await games.GetLaterAsync(cancellation), cancellation);
        }
        return null;
    }
}
