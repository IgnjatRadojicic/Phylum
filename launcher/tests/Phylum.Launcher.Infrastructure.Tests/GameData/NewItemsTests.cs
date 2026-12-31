using System.Globalization;
using System.Text;
using System.Text.RegularExpressions;
using AssetData.Parser;
using Microsoft.Extensions.Logging.Abstractions;
using Phylum.Launcher.Domain.Games;
using Phylum.Launcher.Infrastructure.GameData.NewItems;

namespace Phylum.Launcher.Infrastructure.Tests.GameData;

public sealed partial class NewItemsTests : IDisposable
{
    private readonly DirectoryInfo _home = Directory.CreateTempSubdirectory("phylum-items-");

    public void Dispose() => _home.Delete(recursive: true);

    /// <summary>The game shows its own numbers, so a value that differs from the server's would be a lie to the player.</summary>
    [Fact]
    public void The_items_are_those_of_the_server()
    {
        var server = ServerItem().Matches(ServerFile("abilityitems.cpp")).ToDictionary(item => ushort.Parse(item.Groups[1].Value, CultureInfo.InvariantCulture));
        var powers = Power().Matches(ServerFile("itempowers.cpp")).ToDictionary(power => ushort.Parse(power.Groups[1].Value, CultureInfo.InvariantCulture));
        var items = NewItemList.Read().Items;

        Assert.Equal(server.Keys.Order(), items.Select(item => item.Number));
        foreach (var item in items)
        {
            var told = server[item.Number].Groups;
            Assert.Equal((told[2].Value, told[3].Value, told[4].Value), (item.Level.ToString(CultureInfo.InvariantCulture), item.Class, item.Science));
            Assert.Equal(Bonus().Matches(told[5].Value).ToDictionary(bonus => bonus.Groups[1].Value, bonus => float.Parse(bonus.Groups[2].Value, CultureInfo.InvariantCulture)),
                item.Bonuses.ToDictionary());
            Assert.Equal((powers[item.Number].Groups[2].Value, powers[item.Number].Groups[3].Value), (item.Ability, item.Rank.ToString(CultureInfo.InvariantCulture)));
        }
    }

    [Fact]
    public void The_longer_effects_are_those_of_the_server() =>
        Assert.Equal(LongerEffect().Matches(ServerFile("databalance.cpp")).ToDictionary(item => ushort.Parse(item.Groups[1].Value, CultureInfo.InvariantCulture),
            item => float.Parse(item.Groups[2].Value, CultureInfo.InvariantCulture)), NewItemList.Read().LongerEffects.ToDictionary());

    [Fact]
    public void The_numbers_in_the_script_are_those_of_the_server()
    {
        var script = Encoding.UTF8.GetString(NewItemList.ReadScript());
        var server = Directory.GetFiles(ServerFolder, "scriptvariants_*.cpp").SelectMany(file => ValueFunction().Matches(File.ReadAllText(file)))
            .Select(function => Outdented().Replace(function.Value, "")).ToList();
        Assert.NotEmpty(server);
        Assert.All(server, function => Assert.Contains(function, script, StringComparison.Ordinal));
        Assert.Equal(server.Count, ValueStart().Count(script));
    }

    [Fact]
    public void Each_language_has_a_line_for_everything()
    {
        var list = NewItemList.Read();
        Assert.Equal(["de-de", "en-us", "fr-fr", "pl-pl", "ru-ru"], list.Languages.Keys.Order());
        Assert.All(list.Languages.Values, language =>
        {
            Assert.Equal(list.Items.Select(item => item.Number), language.Names.Keys.Order());
            Assert.All(list.Abilities, ability =>
            {
                var lines = language.Abilities[ability.Name];
                Assert.All(ability.OnlyItemLines ? [lines.FirstItem, lines.SecondItem] : new[] { lines.First, lines.Second, lines.FirstItem, lines.SecondItem }, Assert.NotEmpty);
            });
        });
    }

    [Fact]
    public void A_package_can_be_read_again()
    {
        var path = Path.Combine(_home.FullName, "a.package");
        PackageFile[] files = [new(new ResourceKey(1, 2, 3), [4, 5]), new(new ResourceKey(6, 7, 8), [])];
        PackageWriter.Write(path, files);
        using var package = new DbpfReader(path);
        Assert.Equal(files.Select(file => (file.Key, file.Content.Length)), package.Entries.Select(entry => (entry.Key, entry.MemSize)));
        Assert.Equal(files[0].Content, package.ReadEntry(package.Entries[0]));
        Assert.Equal([path], Directory.GetFiles(_home.FullName));
    }

    [Theory]
    [InlineData(new byte[] { 0, 0, 0, 0, 1, 0, 0, 0 })]
    [InlineData(new byte[] { 0, 0, 0, 0, 255, 255, 255, 255 })]
    public void An_unknown_list_of_assets_is_refused(byte[] list) => Assert.Throws<InvalidDataException>(() => AssetCatalogue.Extend(list, "a", ["b"]));

    [GameFact]
    public async Task The_real_game_gets_the_items_and_loses_them_again()
    {
        var game = LinkedGame();
        var file = NewFile();
        Assert.False(await file.IsWrittenAsync(game, default));
        Assert.True(await file.WriteAsync(game, default));
        Assert.True(await file.IsWrittenAsync(game, default));

        var ours = Directory.GetFiles(game.Folder, "AAPhylum.package", SearchOption.AllDirectories);
        Assert.Equal(6, ours.Length); // Beside the assets, and one for each of the five languages
        using (var package = new DbpfReader(Path.Combine(game.Folder, "Data", "AAPhylum.package")))
        {
            Assert.Equal(35, package.Entries.Count);
        }
        if (Environment.GetEnvironmentVariable("PHYLUM_KEEP_ITEMS") is { Length: > 0 } keep)
        {
            foreach (var path in ours)
            {
                File.Copy(path, Path.Combine(keep, Path.GetRelativePath(game.Folder, path).Replace(Path.DirectorySeparatorChar, '_')), overwrite: true);
            }
        }

        Assert.True(await file.RemoveAsync(game, default));
        Assert.Empty(Directory.GetFiles(game.Folder, "AAPhylum.package", SearchOption.AllDirectories));
        Assert.False(await file.IsWrittenAsync(game, default));
    }

    [GameFact]
    public async Task A_file_of_somebody_else_stays()
    {
        var game = LinkedGame();
        var foreign = Path.Combine(game.Folder, "Data", "AAPhylum.package");
        PackageWriter.Write(foreign, [new(new ResourceKey(1, 2, 3), [4])]);
        var before = await File.ReadAllBytesAsync(foreign);
        Assert.False(await NewFile().WriteAsync(game, default));
        Assert.True(await NewFile().RemoveAsync(game, default));
        Assert.Equal(before, await File.ReadAllBytesAsync(foreign));
    }

    private NewItemsFile NewFile()
    {
        var folders = new LauncherFolders(_home.FullName, Path.Combine(_home.FullName, "server"), _home.FullName);
        Directory.CreateDirectory(folders.ServerData);
        return new NewItemsFile(folders, NullLogger<NewItemsFile>.Instance);
    }

    /// <summary>Links to the real files in folders of our own, so that nothing is written into the game's.</summary>
    private GameInstallation LinkedGame()
    {
        var real = Path.Combine(GameFactAttribute.Game!, "Data");
        var data = Directory.CreateDirectory(Path.Combine(_home.FullName, "game", "Data")).FullName;
        foreach (var package in Directory.GetFiles(real, "*.package"))
        {
            File.CreateSymbolicLink(Path.Combine(data, Path.GetFileName(package)), package);
        }
        foreach (var language in Directory.GetDirectories(Path.Combine(real, "Locale")))
        {
            var own = Directory.CreateDirectory(Path.Combine(data, "Locale", Path.GetFileName(language))).FullName;
            File.CreateSymbolicLink(Path.Combine(own, "Text.package"), Path.Combine(language, "Text.package"));
        }
        return new GameInstallation(Path.GetDirectoryName(data)!, "5.3.0.103");
    }

    private static string ServerFile(string name) => File.ReadAllText(Path.Combine(ServerFolder, name));

    private static string ServerFolder
    {
        get
        {
            var folder = new DirectoryInfo(AppContext.BaseDirectory);
            while (!Directory.Exists(Path.Combine(folder.FullName, "darkspore_server")))
            {
                folder = folder.Parent ?? throw new DirectoryNotFoundException("The server's source is not beside the launcher's.");
            }
            return Path.Combine(folder.FullName, "darkspore_server", "source", "game");
        }
    }

    [GeneratedRegex("""Suffix\((\d+), (\d+), "(\w*)", "(\w+)", \{ (.*?) \}\)""")]
    private static partial Regex ServerItem();

    [GeneratedRegex("""\{ (\w+), ([\d.]+)f \}""")]
    private static partial Regex Bonus();

    [GeneratedRegex("""Raises\((\d+), "(\w+)", (\d)\)""")]
    private static partial Regex Power();

    [GeneratedRegex(@"\{ (100\d\d), ([\d.]+)f \}")]
    private static partial Regex LongerEffect();

    [GeneratedRegex(@"^\t\tfunction values\.\w+\(.*?^\t\tend$", RegexOptions.Multiline | RegexOptions.Singleline)]
    private static partial Regex ValueFunction();

    [GeneratedRegex(@"^function values\.", RegexOptions.Multiline)]
    private static partial Regex ValueStart();

    [GeneratedRegex(@"^\t\t", RegexOptions.Multiline)]
    private static partial Regex Outdented();
}
