using System.Xml.Linq;
using Phylum.Launcher.Application.Games;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Application.Setup;
using Phylum.Launcher.Domain.Profiles;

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
        await _folders.Get<GameService>().ChooseAsync(TemporaryFolders.AddGame(_folders.Steam));

        Assert.Equal(SetupError.GameDamaged, await Steps()[0].RunAsync(new Reports(), default));
        Assert.False(await Steps()[0].IsDoneAsync(default));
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
