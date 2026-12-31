using System.Globalization;
using System.Text.Json;
using System.Xml.Linq;
using AssetData.Parser;
using Phylum.Launcher.Application.GameData;
using Phylum.Launcher.Application.Games;
using Phylum.Launcher.Application.Guide;
using Phylum.Launcher.Domain.Games;
using Phylum.Launcher.Domain.Guide;
using Phylum.Launcher.Infrastructure.Files;
using Phylum.Launcher.Infrastructure.GameData.NewItems;
using Phylum.Launcher.Infrastructure.Guide;

namespace Phylum.Launcher.Infrastructure.GameData;

/// <summary>Builds on what the setup has unpacked.</summary>
internal sealed class HostCatalogue(LauncherFolders folders, GameService games, IGameBookReader book) : IHostCatalogue
{
    private const int Form = 2;

    /// <summary>The game's folder with the pictures of items.</summary>
    private const uint ItemPictures = 0x100D977C;

    private static readonly string[] Variants = ["Alpha", "Beta", "Gamma", "Delta"];

    /// <summary>The items' files call the genesis Quantum by the name it had while the game was made.</summary>
    private const string OldQuantum = "chrono";

    public static string FolderOf(LauncherFolders folders) => Path.Combine(folders.Server, "data", "pictures");

    public async Task WriteAsync(CancellationToken cancellation)
    {
        var folder = FolderOf(folders);
        var mark = new DataMark(Path.Combine(folder, "phylum_pictures.txt"), Form);
        if (await games.GetAsync(cancellation) is not { } game || await mark.FitsAsync(game, cancellation) || await book.ReadAsync(cancellation) is not { } read)
        {
            return;
        }
        if (Directory.Exists(folder))
        {
            Directory.Delete(folder, recursive: true);  // Pictures of another version
        }
        var catalogue = await Task.Run(() => new GameCatalogue(WriteHeroes(read.Heroes, folder), WriteItems(game, folder, cancellation), NewNames()), cancellation);
        await SafeFile.WriteAsync(Path.Combine(folder, GameCatalogue.FileName), JsonSerializer.SerializeToUtf8Bytes(catalogue, CatalogueJson.Default.GameCatalogue), cancellation);
        await mark.WriteAsync(game, cancellation);
    }

    private static List<CatalogueHero> WriteHeroes(IEnumerable<Hero> heroes, string folder)
    {
        var pictures = Directory.CreateDirectory(Path.Combine(folder, GameCatalogue.HeroFolder)).FullName;
        var found = new List<CatalogueHero>();
        foreach (var hero in heroes)
        {
            var noun = DbpfReader.FnvHash(hero.Id + ".Noun");
            if (hero.PicturePath is { } picture)
            {
                File.Copy(picture, Path.Combine(pictures, FormattableString.Invariant($"{noun}.png")), overwrite: true);
            }
            found.Add(new CatalogueHero(noun, $"{hero.Name} {Variants[hero.Variant]}", hero.Genesis.ToString(), hero.Class.ToString()));
        }
        return found;
    }

    private List<CatalogueItem> WriteItems(GameInstallation game, string folder, CancellationToken cancellation)
    {
        var target = Directory.CreateDirectory(Path.Combine(folder, GameCatalogue.ItemFolder)).FullName;
        var texts = new GameTexts(game);
        using var pictures = new InterfacePictures(game);
        var items = new List<CatalogueItem>();
        var written = new HashSet<uint>();
        foreach (var path in Directory.EnumerateFiles(Path.Combine(folders.ServerData, "lootrigblock")))
        {
            cancellation.ThrowIfCancellationRequested();
            var item = XElement.Load(path);
            var id = Whole(item, "rigblockId");
            var picture = DbpfReader.FnvHash(Path.GetFileNameWithoutExtension(Text(item, "rigblockPngKey").Split('!')[^1]));
            var name = Text(item, "rigblockName").Split('!') is [var table, var key] && key.StartsWith("0x", StringComparison.Ordinal)
                && uint.TryParse(key.AsSpan(2), NumberStyles.HexNumber, CultureInfo.InvariantCulture, out var number) ? texts.Find(table, number) : null;
            if (written.Add(picture) && pictures.Find(ItemPictures, picture) is { } content)
            {
                File.WriteAllBytes(Path.Combine(target, FormattableString.Invariant($"{picture}.png")), content);
            }
            items.Add(new CatalogueItem(id, name ?? $"Item {id}", Text(item, "rigblockPartType"),
                [.. NamesIn(item, "scienceTypes").Select(one => one.Equals(OldQuantum, StringComparison.OrdinalIgnoreCase) ? nameof(Genesis.Quantum) : one)], [.. NamesIn(item, "classTypes")],
                Whole(item, "minLevel"), Whole(item, "maxLevel"), Text(item, "isUnique") == "true", picture));
        }
        return [.. SecondWeaponsFirst(items).OrderBy(item => item.Name, StringComparer.Ordinal).ThenBy(item => item.Id)];
    }

    /// <summary>Each hero has a pair of unique weapons. The game keeps the second from dropping, our server the first (HiddenWeapons).</summary>
    private static IEnumerable<CatalogueItem> SecondWeaponsFirst(List<CatalogueItem> items)
    {
        const int firstPair = 10786, lastPair = 10834;
        var levels = items.ToDictionary(item => item.Id, item => item.From);
        return items.Select(item => item.Id is >= firstPair and <= lastPair + 1 && levels.TryGetValue(item.Id % 2 == 0 ? item.Id + 1 : item.Id - 1, out var other)
            ? item with { From = other } : item);
    }

    private static List<CatalogueName> NewNames()
    {
        var list = NewItemList.Read();
        var names = list.Languages["en-us"].Names;
        var heroes = list.Abilities.ToDictionary(ability => ability.Name, ability => ability.Hero);
        return [.. list.Items.Select(item => new CatalogueName(item.Number, names[item.Number], heroes[item.Ability], item.Science == OldQuantum ? nameof(Genesis.Quantum) : Capital(item.Science),
            item.Class.Length > 0 ? [Capital(item.Class)] : [], (int)item.Level))];
    }

    private static string Capital(string word) => char.ToUpperInvariant(word[0]) + word[1..];

    private static string Text(XElement parent, string name) => parent.Element(name)?.Value.Trim() ?? "";

    private static int Whole(XElement parent, string name) => int.TryParse(Text(parent, name), NumberStyles.Integer, CultureInfo.InvariantCulture, out var value) ? value : 0;

    private static IEnumerable<string> NamesIn(XElement item, string list) =>
        (item.Element(list)?.Elements("entry") ?? []).Select(entry => Text(entry, "name")).Where(name => name.Length > 0).Select(name => char.ToUpperInvariant(name[0]) + name[1..]);
}
