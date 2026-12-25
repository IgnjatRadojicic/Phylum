using AssetData.Parser;
using AssetData.Parser.Model;
using Phylum.Launcher.Application.GameData;
using Phylum.Launcher.Application.Setup;
using Phylum.Launcher.Domain.Games;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Infrastructure.GameData;

/// <summary>
/// Gives the server the walking map and the solid shapes of each level, and the heroes' and players' pictures. Enemies
/// find their way on the first, shots stop at the second, and a new player's game waits at the login until it has the heroes'.
/// </summary>
internal sealed class LevelDataWriter(LauncherFolders folders) : IGameDataWriter
{
    private const int Form = 2;
    private const uint LevelType = 0xB9193960;
    private const uint NavigationType = 0x1999AE0B;
    private const uint PictureType = 0x2F7D0004;
    private const uint PictureLabelType = 0x030BDEE3;
    private const uint SmallPictures = 0x40626200;  // The group of those with 128 x 128 pixels
    private const uint PlayerPictureGroup = 0x011C0C59;  // The game finds avatar0.png to avatar16.png in it

    private readonly DataMark _mark = new(Path.Combine(folders.ServerData, "phylum_levels.txt"), Form);

    public SetupStage Stage => SetupStage.PrepareLevels;

    public Task<bool> IsWrittenAsync(GameInstallation game, CancellationToken cancellation) => _mark.FitsAsync(game, cancellation);

    public async Task WriteAsync(GameInstallation game, IProgress<double> progress, CancellationToken cancellation)
    {
        await Task.Run(() =>
        {
            using var assets = GamePackage.Open(game, "AssetData_Binary");
            WriteLevels(game, assets, progress, cancellation);
            WriteHeroPictures(game, HeroesIn(assets));
            WritePlayerPictures(game);
        }, cancellation);
        await _mark.WriteAsync(game, cancellation);
    }

    private void WriteLevels(GameInstallation game, GamePackage assets, IProgress<double> progress, CancellationToken cancellation)
    {
        using var shapes = GamePackage.Open(game, "Levels");
        var maps = shapes.OfType(NavigationType).ToLookup(entry => entry.Key.InstanceId);
        var walls = new WallShapes(shapes);
        var navigationFolder = Directory.CreateDirectory(Path.Combine(folders.ServerData, "navigation")).FullName;
        var wallsFolder = Directory.CreateDirectory(Path.Combine(folders.ServerData, "walls")).FullName;

        var levels = assets.ListAssets().Zip(assets.Entries).Where(asset => asset.Second.Key.TypeId == LevelType).ToList();
        for (var i = 0; i < levels.Count; i++)
        {
            cancellation.ThrowIfCancellationRequested();
            var (name, entry) = levels[i];
            var level = assets.Read(entry);

            // A level names its walking map at +24, and that map's group holds the shapes as well. Test levels have none.
            if (level.Length >= 32 && BitConverter.ToUInt32(level, 28) == NavigationType
                && maps[BitConverter.ToUInt32(level, 24)].LastOrDefault() is { MemSize: > 0 } map)
            {
                var plainName = name[..name.LastIndexOf('.')];
                File.WriteAllBytes(Path.Combine(navigationFolder, plainName + ".bfx"), shapes.Read(map));
                File.WriteAllBytes(Path.Combine(wallsFolder, plainName + ".walls"), walls.Of(map.Key.GroupId));
            }
            progress.Report((i + 1d) / levels.Count);
        }
    }

    /// <summary>The number of each hero's noun, by the asset number that the hero's picture is labelled with.</summary>
    private static Dictionary<ulong, uint> HeroesIn(GamePackage assets)
    {
        var parser = new AssetParser();
        var layout = parser.GetFileType("Noun")!;
        return assets.ListAssets().Zip(assets.Entries)
            .Where(asset => asset.First.StartsWith("PC_", StringComparison.Ordinal) && asset.First.EndsWith(".Noun", StringComparison.OrdinalIgnoreCase))
            .Select(asset => (Noun: DbpfReader.FnvHash(asset.First), Parts: parser.Parse(assets.Read(asset.Second), layout.RootStruct, layout.HeaderSize).Children))
            .ToDictionary(hero => (ulong)hero.Parts.OfType<NumberValue>().First(part => part.Name == "assetId").Value, hero => hero.Noun);
    }

    private void WriteHeroPictures(GameInstallation game, Dictionary<ulong, uint> heroes)
    {
        using var package = GamePackage.Open(game, "PreBaked");
        var folder = Directory.CreateDirectory(Path.Combine(folders.Server, "data", "www", "static", "template_png")).FullName;
        var pictures = package.OfType(PictureType).Where(entry => entry.Key.GroupId == SmallPictures).ToLookup(entry => entry.Key.InstanceId);
        foreach (var label in package.OfType(PictureLabelType).Where(entry => entry.Key.GroupId == SmallPictures))
        {
            var hero = System.Buffers.Binary.BinaryPrimitives.ReadUInt32BigEndian(package.Read(label).AsSpan(8));
            if (heroes.TryGetValue(hero, out var noun))
            {
                foreach (var picture in pictures[label.Key.InstanceId])
                {
                    File.WriteAllBytes(Path.Combine(folder, $"{noun}_thumb.png"), package.Read(picture));
                }
            }
        }
    }

    private void WritePlayerPictures(GameInstallation game)
    {
        using var package = GamePackage.Open(game, "UI");
        var pictures = package.OfType(PictureType).Where(entry => entry.Key.GroupId == PlayerPictureGroup).ToLookup(entry => entry.Key.InstanceId);
        foreach (var picture in ProfilePicture.All)
        {
            foreach (var entry in pictures[DbpfReader.FnvHash($"avatar{picture.Number}")])
            {
                var path = PlayerPictures.PathOf(folders, picture);
                Directory.CreateDirectory(Path.GetDirectoryName(path)!);
                File.WriteAllBytes(path, package.Read(entry));
            }
        }
    }
}
