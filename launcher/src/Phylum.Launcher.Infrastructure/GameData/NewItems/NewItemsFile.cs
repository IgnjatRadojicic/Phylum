using AssetData.Parser;
using Microsoft.Extensions.Logging;
using Phylum.Launcher.Application.GameData;
using Phylum.Launcher.Domain.Games;
using Phylum.Launcher.Infrastructure.Guide;

namespace Phylum.Launcher.Infrastructure.GameData.NewItems;

/// <summary>
/// The packages that let the game show the new items. They are made on the player's computer, out of the player's own game and our
/// list, and lie in the launcher's folder. While the game runs, our helper shows them to it as if they were in its own (client_hook).
/// </summary>
internal sealed partial class NewItemsFile(LauncherFolders folders, ILogger<NewItemsFile> log) : INewItemsFile
{
    /// <summary>The game opens every package by itself, and of two with the same asset the first counts. Our helper shows it this one first.</summary>
    private const string Name = "AAPhylum.package";

    private const int Form = 2;
    private const uint SuffixType = 0x447DC2E5, ScriptType = 0x3681D755, ScriptGroup = 0x7153BBB1;

    private readonly DataMark _mark = new(Path.Combine(folders.MoreGameData, "made-from.txt"), Form);

    public async Task<bool> IsWrittenAsync(GameInstallation game, GameInstallation? later, CancellationToken cancellation) =>
        FilesFor(game).All(file => File.Exists(file.Path)) && await _mark.FitsAsync(game, cancellation, later);

    public Task<bool> WriteAsync(GameInstallation game, GameInstallation? later, CancellationToken cancellation) => Task.Run(() =>
    {
        try
        {
            Write(game, later, cancellation);
            return true;
        }
        catch (Exception fault) when (fault is IOException or UnauthorizedAccessException or InvalidDataException)
        {
            CannotWrite(fault);
            return false;
        }
    }, cancellation);

    private void Write(GameInstallation game, GameInstallation? later, CancellationToken cancellation)
    {
        if (Directory.Exists(folders.MoreGameData))
        {
            Directory.Delete(folders.MoreGameData, recursive: true); // Another language may have been there
        }
        var list = NewItemList.Read();
        var looks = TakeLooks(list, later);
        foreach (var (path, language) in FilesFor(game))
        {
            cancellation.ThrowIfCancellationRequested();
            Directory.CreateDirectory(Path.GetDirectoryName(path)!);
            PackageWriter.Write(path, language is null ? Assets(game, list, looks) : Texts(game, list, language));
        }
        _mark.Write(game, looks is null ? null : later); // Without its looks we try again the next time
    }

    [LoggerMessage(LogLevel.Warning, "The game gets no new items.")]
    private partial void CannotWrite(Exception fault);

    /// <summary>One for all languages, and one with the texts for each language that the game has. Their places are those in the game's Data folder.</summary>
    private IEnumerable<(string Path, string? Language)> FilesFor(GameInstallation game) => NewItemList.Read().Languages.Keys
        .Where(language => File.Exists(Path.Combine(game.Folder, "Data", "Locale", language, "Text.package")))
        .Select(language => (Path.Combine(folders.MoreGameData, "Locale", language, Name), (string?)language))
        .Prepend((Path.Combine(folders.MoreGameData, Name), null));

    private static List<PackageFile> Assets(GameInstallation game, NewItemList list, List<PackageFile>? looks)
    {
        using var assets = GamePackage.Open(game, "AssetData_Binary");
        var catalogue = AssetCatalogue.Extend(assets.Read(AssetCatalogue.Key), "_generated/LootSuffix10240.LootSuffix", [.. list.Items.Select(item => $"_generated/{item.AssetName}.LootSuffix")]);
        foreach (var (like, names) in NewItemLooks.Kinds(list))
        {
            catalogue = AssetCatalogue.Extend(catalogue, like, names);
        }
        var form = assets.Read(Suffix(NewItem.Form));
        return
        [
            new(AssetCatalogue.Key, catalogue),
            .. list.Items.Select(item => new PackageFile(Suffix(item.AssetName), item.Fill(form))),
            .. list.LongerEffects.Select(item => new PackageFile(Suffix($"LootSuffix{item.Key}"), NewItem.WithLongerEffects(assets.Read(Suffix($"LootSuffix{item.Key}")), item.Value))),
            new(new ResourceKey(ScriptType, ScriptGroup, DbpfReader.FnvHash("ability_phylum_items")), NewItemList.ReadScript()),
            .. looks ?? NewItemLooks.FromGame(assets, list),
        ];
    }

    /// <returns>EA's own, or null if there are none to be had.</returns>
    private List<PackageFile>? TakeLooks(NewItemList list, GameInstallation? later)
    {
        try
        {
            return later is null ? null : NewItemLooks.FromLater(later, list);
        }
        catch (Exception fault) when (fault is IOException or UnauthorizedAccessException or InvalidDataException)
        {
            CannotTakeLooks(fault);
            return null;
        }
    }

    [LoggerMessage(LogLevel.Warning, "The later game does not give its looks.")]
    private partial void CannotTakeLooks(Exception fault);

    private static ResourceKey Suffix(string name) => new(SuffixType, 0, DbpfReader.FnvHash(name));

    private static List<PackageFile> Texts(GameInstallation game, NewItemList list, string language)
    {
        var texts = new GameTexts(game, language);
        return [new(NewItemTexts.Key, NewItemTexts.Write(list, list.Languages[language], texts.FindAsWritten))];
    }
}
