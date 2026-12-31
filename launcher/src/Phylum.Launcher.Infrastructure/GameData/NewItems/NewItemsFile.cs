using AssetData.Parser;
using Microsoft.Extensions.Logging;
using Phylum.Launcher.Application.GameData;
using Phylum.Launcher.Domain.Games;
using Phylum.Launcher.Infrastructure.Guide;

namespace Phylum.Launcher.Infrastructure.GameData.NewItems;

/// <summary>
/// The packages that let the game show the new items. They are made on the player's computer, out of the player's own game and our
/// list, and lie beside the game's files. No file of the game is changed.
/// </summary>
internal sealed partial class NewItemsFile(LauncherFolders folders, ILogger<NewItemsFile> log) : INewItemsFile
{
    /// <summary>The game opens every package by itself, and of two with the same asset the first counts. So it comes before AssetData_Binary.</summary>
    private const string Name = "AAPhylum.package";

    private const int Form = 1;
    private const uint SuffixType = 0x447DC2E5, ScriptType = 0x3681D755, ScriptGroup = 0x7153BBB1;

    private readonly DataMark _mark = new(Path.Combine(folders.ServerData, "phylum_new_items.txt"), Form);

    public async Task<bool> IsWrittenAsync(GameInstallation game, CancellationToken cancellation) =>
        PathsIn(game).All(file => IsOurs(file.Path)) && await _mark.FitsAsync(game, cancellation);

    public Task<bool> IsThereAsync(GameInstallation game, CancellationToken cancellation) => Task.Run(() => PathsIn(game).Any(file => IsOurs(file.Path)), cancellation);

    public Task<bool> WriteAsync(GameInstallation game, CancellationToken cancellation) => TryAsync(() =>
        {
            var list = NewItemList.Read();
            var paths = PathsIn(game).ToList();
            if (paths.FirstOrDefault(file => File.Exists(file.Path) && !IsOurs(file.Path)) is { Path: { } foreign })
            {
                throw new IOException($"{foreign} is not ours.");
            }
            foreach (var (path, language) in paths)
            {
                cancellation.ThrowIfCancellationRequested();
                PackageWriter.Write(path, language is null ? Assets(game, list) : Texts(game, list, language));
            }
            _mark.Write(game);
        }, cancellation);

    public Task<bool> RemoveAsync(GameInstallation game, CancellationToken cancellation) => TryAsync(() =>
    {
        foreach (var (path, _) in PathsIn(game).Where(file => IsOurs(file.Path)))
        {
            File.Delete(path);
        }
    }, cancellation);

    private async Task<bool> TryAsync(Action change, CancellationToken cancellation)
    {
        try
        {
            await Task.Run(change, cancellation);
            return true;
        }
        catch (Exception fault) when (fault is IOException or UnauthorizedAccessException or InvalidDataException)
        {
            CannotChange(fault);
            return false;
        }
    }

    [LoggerMessage(LogLevel.Warning, "The file for the new items stays as it is.")]
    private partial void CannotChange(Exception fault);

    /// <summary>One for all languages, and one with the texts beside those of each language that the game has.</summary>
    private static IEnumerable<(string Path, string? Language)> PathsIn(GameInstallation game)
    {
        var data = Path.Combine(game.Folder, "Data");
        return NewItemList.Read().Languages.Keys.Where(language => File.Exists(Path.Combine(data, "Locale", language, "Text.package")))
            .Select(language => (Path.Combine(data, "Locale", language, Name), (string?)language))
            .Prepend((Path.Combine(data, Name), null));
    }

    private static List<PackageFile> Assets(GameInstallation game, NewItemList list)
    {
        using var assets = GamePackage.Open(game, "AssetData_Binary");
        var catalogue = Read(AssetCatalogue.Key);
        var form = Read(Suffix(NewItem.Form));
        return
        [
            new(AssetCatalogue.Key, AssetCatalogue.Extend(catalogue, "_generated/LootSuffix10240.LootSuffix", [.. list.Items.Select(item => $"_generated/{item.AssetName}.LootSuffix")])),
            .. list.Items.Select(item => new PackageFile(Suffix(item.AssetName), item.Fill(form))),
            .. list.LongerEffects.Select(item => new PackageFile(Suffix($"LootSuffix{item.Key}"), NewItem.WithLongerEffects(Read(Suffix($"LootSuffix{item.Key}")), item.Value))),
            new(new ResourceKey(ScriptType, ScriptGroup, DbpfReader.FnvHash("ability_phylum_items")), NewItemList.ReadScript()),
        ];

        byte[] Read(ResourceKey key) => assets.Entries.FirstOrDefault(entry => entry.Key == key) is { } entry ? assets.Read(entry)
            : throw new InvalidDataException($"AssetData_Binary.package has no {key}.");
    }

    private static ResourceKey Suffix(string name) => new(SuffixType, 0, DbpfReader.FnvHash(name));

    private static List<PackageFile> Texts(GameInstallation game, NewItemList list, string language)
    {
        var texts = new GameTexts(game, language);
        return [new(NewItemTexts.Key, NewItemTexts.Write(list, list.Languages[language], texts.FindAsWritten))];
    }

    /// <summary>Whether we made it: it holds our table of texts, or our script.</summary>
    private static bool IsOurs(string path)
    {
        if (!File.Exists(path))
        {
            return false;
        }
        try
        {
            using var package = new DbpfReader(path);
            return package.Entries.Any(entry => entry.Key == NewItemTexts.Key || entry.Key.InstanceId == DbpfReader.FnvHash("ability_phylum_items"));
        }
        catch (Exception fault) when (fault is InvalidDataException or EndOfStreamException)
        {
            return false;
        }
    }
}
