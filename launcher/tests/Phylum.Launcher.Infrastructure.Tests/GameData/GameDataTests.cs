using System.Xml.Linq;
using Phylum.Launcher.Application.Games;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Application.Setup;
using Phylum.Launcher.Domain.Games;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Launcher.Infrastructure.GameData;

namespace Phylum.Launcher.Infrastructure.Tests.GameData;

/// <summary>The setup steps that take data out of the game, in the order they really run.</summary>
public sealed class GameDataTests : IDisposable
{
    private readonly TemporaryFolders _folders = new();

    public void Dispose() => _folders.Dispose();

    [GameFact]
    public async Task Takes_all_that_the_server_needs_out_of_the_game()
    {
        await _folders.Get<GameService>().ChooseAsync(GameFactAttribute.Game!);
        var reports = new Reports();
        foreach (var step in Steps())
        {
            Assert.False(await step.IsDoneAsync(default));
            Assert.Null(await step.RunAsync(reports, default));
            Assert.True(await step.IsDoneAsync(default));
        }
        Assert.All(reports.All, done => Assert.InRange(done, 0, 1));

        Assert.Equal(1029, Files("*.lua").Length);
        Assert.Equal(4971, Files("*.Noun.xml").Length);
        Assert.Equal(60, Files("*.bfx").Length);
        Assert.Equal(60, Files("*.walls").Length);
        Assert.Equal(100, Directory.GetFiles(Path.Combine(_folders.Folders.Server, "data", "www", "static", "template_png")).Length);
        Assert.Equal(ProfilePicture.All, (await _folders.Get<IPlayerPictures>().ReadAsync(default)).Keys);
        Assert.True(File.Exists(In("markerset", "nocturna_2_AI _1.Markerset.xml")), "Names with a space are cut.");
        Assert.False(Directory.Exists(_folders.Folders.ServerData + ".unfinished"));

        // The hero's abilities are where the server looks for them
        Assert.Equal("LightningRogueBasic", Read("playerclass", "PC_EL_Rogue_v2.playerClass.xml").Element("specialAbility1")!.Value);
        Assert.Equal("LightningRoguePassive", Read("playerclass", "PC_EL_Rogue_v2.playerClass.xml").Elements("sharedAbilityOffset").Single(field => !field.HasElements).Value);
    }

    [Fact]
    public async Task Says_so_when_a_file_of_the_game_is_damaged()
    {
        var game = TemporaryFolders.AddGame(_folders.Steam);
        await _folders.Get<GameService>().ChooseAsync(game);

        Assert.Equal(SetupError.GameDamaged, await Steps()[0].RunAsync(new Reports(), default));
        Assert.False(await Steps()[0].IsDoneAsync(default));
        // Nor does it keep the file from Steam, which has to replace it
        using var free = new FileStream(Path.Combine(game, "Data", "AssetData_Binary.package"), FileMode.Open, FileAccess.ReadWrite, FileShare.None);
    }

    [GameFact]
    public async Task Says_so_when_a_file_is_damaged_in_the_middle()
    {
        var game = TemporaryFolders.AddGame(_folders.Steam);
        foreach (var name in (string[])["AssetData_Binary.package", "ServerData.package"])
        {
            File.Copy(Path.Combine(GameFactAttribute.Game!, "Data", name), Path.Combine(game, "Data", name), overwrite: true);
        }
        var path = Path.Combine(game, "Data", "AssetData_Binary.package");
        using (var file = File.OpenWrite(path))
        {
            file.Position = file.Length / 2;
            file.Write([.. Enumerable.Repeat((byte)0xFF, 4096)]);
        }
        await _folders.Get<GameService>().ChooseAsync(game);
        Assert.Equal(SetupError.GameDamaged, await Steps()[0].RunAsync(new Reports(), default));
        using var free = new FileStream(path, FileMode.Open, FileAccess.ReadWrite, FileShare.None);
    }

    [Fact]
    public async Task A_file_that_Steam_has_repaired_counts_as_new()
    {
        var game = new GameInstallation(TemporaryFolders.AddGame(_folders.Steam), "5.3.0.103");
        var mark = new DataMark(Path.Combine(_folders.Steam, "mark"), 1);
        await mark.WriteAsync(game, default);
        Assert.True(await mark.FitsAsync(game, default));
        await File.WriteAllTextAsync(Path.Combine(game.Folder, "Data", "Levels.package"), "repaired");
        Assert.False(await mark.FitsAsync(game, default));
    }

    private ISetupStep[] Steps() => [.. _folders.Get<IEnumerable<ISetupStep>>().OrderBy(step => step.Stage)];

    private string In(params string[] path) => Path.Combine([_folders.Folders.ServerData, .. path]);

    private string[] Files(string pattern) => Directory.GetFiles(In(Path.GetDirectoryName(pattern)!), Path.GetFileName(pattern), SearchOption.AllDirectories);

    private XElement Read(params string[] path) => XDocument.Load(In(path)).Root!;

    private sealed class Reports : IProgress<double>
    {
        public List<double> All { get; } = [];

        public void Report(double value) => All.Add(value);
    }
}
