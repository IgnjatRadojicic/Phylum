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
        var script = Encoding.UTF8.GetString(NewItemList.ReadScript()).ReplaceLineEndings("\n"); // Git may give Windows its own
        var server = Directory.GetFiles(ServerFolder, "scriptvariants_*.cpp").SelectMany(file => ValueFunction().Matches(File.ReadAllText(file).ReplaceLineEndings("\n")))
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
    public async Task The_real_game_gets_the_items_beside_its_own_files()
    {
        var (file, game) = (NewFile(), RealGame);
        Assert.False(await file.IsWrittenAsync(game, later: null, default));
        Assert.True(await file.WriteAsync(game, later: null, default));
        Assert.True(await file.IsWrittenAsync(game, later: null, default));

        var languages = NewItemList.Read().Languages.Keys.Where(language => File.Exists(Path.Combine(game.Folder, "Data", "Locale", language, "Text.package")));
        Assert.Equal(languages.Select(language => Path.Combine(More, "Locale", language, "AAPhylum.package")).Append(Main).Order(), Directory.GetFiles(More, "*.package", SearchOption.AllDirectories).Order());
        using (var package = new DbpfReader(Main))
        {
            Assert.Equal(35 + NewItemList.Read().Looks.Count, package.Entries.Count);
            // The game closes at a list that does not go up. Each new name has to be found in it, and nothing may be left over
            var catalogue = package.ReadEntry(package.Entries.Single(entry => entry.Key == AssetCatalogue.Key))!;
            Assert.All(NewItemList.Read().Looks.Keys, look => AssetCatalogue.Extend(catalogue, look, []));
        }
        if (Environment.GetEnvironmentVariable("PHYLUM_KEEP_ITEMS") is { Length: > 0 } keep)
        {
            foreach (var path in Directory.GetFiles(More, "*.package", SearchOption.AllDirectories))
            {
                Directory.CreateDirectory(Path.GetDirectoryName(Path.Combine(keep, Path.GetRelativePath(More, path)))!);
                File.Copy(path, Path.Combine(keep, Path.GetRelativePath(More, path)), overwrite: true);
            }
        }
        File.Delete(Main);
        Assert.False(await file.IsWrittenAsync(game, later: null, default));
    }

    [GameFact]
    public async Task A_later_game_gives_its_looks()
    {
        if (Environment.GetEnvironmentVariable("PHYLUM_TEST_LATER_GAME") is not { Length: > 0 } folder)
        {
            return;
        }
        var (file, later) = (NewFile(), new GameInstallation(folder, (await File.ReadAllTextAsync(Path.Combine(folder, "DarksporeBin", "version_bin.txt"))).Trim()));
        Assert.True(later.IsLater);
        await file.WriteAsync(RealGame, later: null, default);
        var similar = new FileInfo(Main).Length;
        Assert.False(await file.IsWrittenAsync(RealGame, later, default));
        Assert.True(await file.WriteAsync(RealGame, later, default));
        Assert.True(await file.IsWrittenAsync(RealGame, later, default));
        using (var package = new DbpfReader(Main))
        {
            Assert.Equal(39 + NewItemList.Read().Looks.Count, package.Entries.Count); // And all effects together, in four forms
        }
        if (Environment.GetEnvironmentVariable("PHYLUM_KEEP_LATER") is { Length: > 0 } keep)
        {
            File.Copy(Main, Path.Combine(keep, "AAPhylum.package"), overwrite: true);
        }

        // One that is broken: the items look like something all the same
        var broken = new GameInstallation(_home.FullName, "5.3.0.104");
        Assert.True(await file.WriteAsync(RealGame, broken, default));
        Assert.Equal(similar, new FileInfo(Main).Length);
        Assert.False(await file.IsWrittenAsync(RealGame, broken, default)); // So it is tried again, and nobody says that they are EA's
        Assert.True(await file.WriteAsync(RealGame, RealGame with { Version = "5.3.0.104" }, default)); // One that does not have them yet
        Assert.Equal(similar, new FileInfo(Main).Length);
    }

    private static GameInstallation RealGame => new(GameFactAttribute.Game!, "5.3.0.103");

    private string More => Path.Combine(_home.FullName, "game-data");

    private string Main => Path.Combine(More, "AAPhylum.package");

    private NewItemsFile NewFile() =>
        new(new LauncherFolders(_home.FullName, Path.Combine(_home.FullName, "server"), _home.FullName), NullLogger<NewItemsFile>.Instance);

    private static string ServerFile(string name) => File.ReadAllText(Path.Combine(ServerFolder, name)).ReplaceLineEndings("\n");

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
