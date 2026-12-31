using AssetData.Parser;
using Phylum.Launcher.Domain.Games;

namespace Phylum.Launcher.Infrastructure.GameData.NewItems;

/// <summary>
/// What the new items look like. EA made looks for them after the version that Steam has. Who has a later Darkspore too gets those out of
/// it, everybody else the looks beside them in our list, which the game already has.
/// </summary>
internal static class NewItemLooks
{
    /// <summary>All effects of the game together. EA's later one has everything in the older one, and more.</summary>
    private const uint EffectsType = 0xEA5118B0, MainEffects = 0xC1195706;

    private static readonly Dictionary<string, uint> Types = new() { [".ServerEventDef"] = 0x92EA4AAC, [".Noun"] = 0x76A8F7D8 };

    /// <summary>The kinds of the new looks. Each names one that the game has, and all new ones.</summary>
    public static IEnumerable<(string Like, IReadOnlyCollection<string> Names)> Kinds(NewItemList list) =>
        list.Looks.GroupBy(look => Path.GetExtension(look.Key), (_, looks) => looks.ToList()).Select(looks => (looks[0].Value, (IReadOnlyCollection<string>)[.. looks.Select(look => look.Key)]));

    public static IEnumerable<PackageFile> FromGame(GamePackage assets, NewItemList list) => list.Looks.Select(look => new PackageFile(KeyOf(look.Key), assets.Read(KeyOf(look.Value))));

    /// <exception cref="InvalidDataException">It does not have all of them.</exception>
    public static List<PackageFile> FromLater(GameInstallation later, NewItemList list)
    {
        using var assets = GamePackage.Open(later, "AssetData_Binary");
        using var effects = GamePackage.Open(later, "Effects");
        var together = effects.OfType(EffectsType).Where(entry => entry.Key.InstanceId == MainEffects).ToList();
        return together.Count == 0 ? throw new InvalidDataException("Effects.package has another form.")
            : [.. list.Looks.Keys.Select(KeyOf).Select(key => new PackageFile(key, assets.Read(key))), .. together.Select(entry => new PackageFile(entry.Key, effects.Read(entry)))];
    }

    private static ResourceKey KeyOf(string name) => new(Types[Path.GetExtension(name)], 0, DbpfReader.FnvHash(Path.GetFileNameWithoutExtension(name)));
}
