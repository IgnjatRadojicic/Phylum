using System.Formats.Tar;
using System.IO.Compression;
using System.Text.Json;
using Phylum.Launcher.Application.GameData;
using Phylum.Launcher.Application.Games;
using Phylum.Launcher.Application.Setup;
using Phylum.Launcher.Infrastructure.GameData;

namespace Phylum.Launcher.Infrastructure.Tests.GameData;

/// <summary>The file that a host copies to their server.</summary>
public sealed class HostFilesTests : IDisposable
{
    private readonly TemporaryFolders _folders = new();

    public void Dispose() => _folders.Dispose();

    [Fact]
    public async Task It_has_what_came_out_of_the_game_and_nothing_of_the_player()
    {
        var data = Path.Combine(_folders.Folders.Server, "data");
        Write(Path.Combine(data, "serverdata", "noun", "nocturna 2.Noun.xml"), "a noun");
        Write(Path.Combine(data, "www", "static", "template_png", "1.png"), "a hero");
        Write(Path.Combine(data, "www", "static", "avatar_png", "2.png"), "a face");
        Write(Path.Combine(data, "www", "static", "web", "index.html"), "comes with the server");
        Write(Path.Combine(_folders.Folders.HeroPictures, "4_3_large.png"), "mine");
        Write(_folders.SavePath("me"), "mine");
        using var file = new MemoryStream();

        await _folders.Get<IGameDataPack>().WriteAsync(file, new Progress<double>(), default);

        file.Position = 0;
        var found = new List<(string Name, string Content)>();
        await using var tar = new TarReader(new GZipStream(file, CompressionMode.Decompress));
        while (await tar.GetNextEntryAsync() is { } entry)
        {
            Assert.Equal((TarEntryType.RegularFile, 0, ""), (entry.EntryType, entry.Uid, ((PosixTarEntry)entry).UserName));  // Nothing says who has made it
            found.Add((entry.Name, await new StreamReader(entry.DataStream!).ReadToEndAsync()));
        }
        Assert.Equal([("game-data/serverdata/noun/nocturna 2.Noun.xml", "a noun"), ("game-data/www/static/avatar_png/2.png", "a face"), ("game-data/www/static/template_png/1.png", "a hero")], found.OrderBy(one => one.Name, StringComparer.Ordinal));
    }

    [Fact]
    public async Task Without_the_game_there_is_no_file()
    {
        using var file = new MemoryStream();
        var service = new HostFilesService(new SetupService(_folders.Get<IEnumerable<ISetupStep>>()), _folders.Get<IHostCatalogue>(), _folders.Get<IGameDataPack>());

        Assert.Equal(SetupError.GameNotFound, await service.WriteAsync(file, new Progress<SetupProgress>()));

        Assert.Equal(0, file.Length);
    }

    /// <summary>Into PHYLUM_TEST_HOST_FILES if that is set, to try it with docker/package/setup.sh.</summary>
    [GameFact]
    public async Task The_real_game_becomes_one_small_file()
    {
        await _folders.Get<GameService>().ChooseAsync(GameFactAttribute.Game!);
        var path = Environment.GetEnvironmentVariable("PHYLUM_TEST_HOST_FILES") ?? Path.Combine(_folders.Folders.Data, "pack.tar.gz");
        Directory.CreateDirectory(Path.GetDirectoryName(path)!);
        await using var file = File.Create(path);

        Assert.Null(await new HostFilesService(new SetupService(_folders.Get<IEnumerable<ISetupStep>>()), _folders.Get<IHostCatalogue>(), _folders.Get<IGameDataPack>()).WriteAsync(file, new Progress<SetupProgress>()));

        Assert.InRange(file.Length, 20_000_000, 80_000_000);
        await AssertCatalogueAsync(HostCatalogue.FolderOf(_folders.Folders));
    }

    /// <summary>The server knows the heroes by the names in this file, and the door by those in the catalogue.</summary>
    private static async Task AssertCatalogueAsync(string folder)
    {
        var catalogue = (await GameCatalogue.LoadAsync(folder, default))!;

        using var templates = JsonDocument.Parse(await File.ReadAllBytesAsync(Path.Combine(AppContext.BaseDirectory, "creature_templates.json")));
        var known = (templates.RootElement.ValueKind == JsonValueKind.Array ? templates.RootElement : templates.RootElement.EnumerateObject().First().Value).EnumerateArray()
            .Select(one => (one.GetProperty("id").GetUInt32(), one.GetProperty("name").GetString()!));
        Assert.Equal(known.Order(), catalogue.Heroes.Select(hero => (hero.Noun, hero.Name)).Order());
        Assert.All(catalogue.Heroes, hero => Assert.True(File.Exists(Path.Combine(folder, "heroes", $"{hero.Noun}.png")), hero.Name));

        Assert.Equal(2408, catalogue.Items.Count);
        Assert.All(catalogue.Items, item => Assert.True(File.Exists(Path.Combine(folder, "items", $"{item.Picture}.png")), item.Name));
        Assert.DoesNotContain(catalogue.Items, item => item.Name.StartsWith("Item ", StringComparison.Ordinal) || item.Genesis.Count == 0 || item.Classes.Count == 0);
        Assert.Equal(["Defense", "Foot", "Grasper", "Offense", "Utility", "Weapon"], catalogue.Items.Select(item => item.Slot).Distinct().Order());
        Assert.Equal(["Bio", "Cyber", "Necro", "Plasma", "Quantum"], catalogue.Items.SelectMany(item => item.Genesis).Distinct().Order());
    }

    private static void Write(string path, string content)
    {
        Directory.CreateDirectory(Path.GetDirectoryName(path)!);
        File.WriteAllText(path, content);
    }
}
