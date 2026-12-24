using Phylum.Launcher.Application.Games;
using Phylum.Launcher.Application.Settings;

namespace Phylum.Launcher.Infrastructure.Tests.Games;

public sealed class GameFolderTests : IDisposable
{
    private readonly TemporaryFolders _home = new();

    private GameService Service => _home.Get<GameService>();

    private string SettingsPath => Path.Combine(_home.Folders.Data, "settings.json");

    public void Dispose() => _home.Dispose();

    [Fact]
    public async Task Finds_the_game_beside_Steam()
    {
        var folder = TemporaryFolders.AddGame(_home.Steam);

        var game = (await Service.FindAsync()).Value!;
        Assert.Equal((folder, "5.3.0.103"), (game.Folder, game.Version));
        Assert.Equal(game, await Service.GetAsync());
    }

    [Theory]
    [InlineData(4, true)]
    [InlineData(68, true)]  // Installed, with a note that does not matter here
    [InlineData(1026, false)]  // Downloading
    public async Task Leaves_a_game_alone_that_Steam_is_still_downloading(int state, bool isFound)
    {
        TemporaryFolders.AddGame(_home.Steam);
        await File.WriteAllTextAsync(Path.Combine(_home.Steam, "steamapps", "appmanifest_99890.acf"), $$"""
            "AppState"
            {
            	"appid"		"99890"
            	"StateFlags"		"{{state}}"
            }
            """);

        Assert.Equal(isFound, (await Service.FindAsync()).IsSuccess);
    }

    [Fact]
    public async Task Finds_the_game_in_another_library()
    {
        var library = Path.Combine(_home.Folders.Data, "second drive");
        var folder = TemporaryFolders.AddGame(library);
        Directory.CreateDirectory(Path.Combine(_home.Steam, "steamapps"));
        await File.WriteAllTextAsync(Path.Combine(_home.Steam, "steamapps", "libraryfolders.vdf"), $$"""
            "libraryfolders"
            {
            	"0"
            	{
            		"path"		"{{_home.Steam.Replace(@"\", @"\\", StringComparison.Ordinal)}}"
            		"label"		""
            	}
            	"1"
            	{
            		"path"		"{{library.Replace(@"\", @"\\", StringComparison.Ordinal)}}"
            	}
            }
            """);

        Assert.Equal(folder, (await Service.FindAsync()).Value?.Folder);
    }

    [Fact]
    public async Task Finds_nothing_without_Steam() => Assert.Equal(GameError.NotFound, (await Service.FindAsync()).Error);

    [Theory]
    [InlineData("Data/ServerData.package")]
    [InlineData("DarksporeBin/Darkspore.exe")]
    [InlineData("DarksporeBin/version_bin.txt")]
    public async Task A_game_that_misses_a_file_does_not_count(string file)
    {
        File.Delete(Path.Combine(TemporaryFolders.AddGame(_home.Steam), file));

        Assert.Equal(GameError.NotFound, (await Service.FindAsync()).Error);
    }

    [Fact]
    public async Task Damaged_settings_are_the_defaults_again()
    {
        TemporaryFolders.AddGame(_home.Steam);
        await Service.FindAsync();
        await File.WriteAllTextAsync(SettingsPath, "{ half a fi");

        Assert.Equal(new LauncherSettings(), await _home.Get<ISettingsStore>().LoadAsync(default));
        Assert.True((await Service.FindAsync()).IsSuccess);
        Assert.NotNull(await Service.GetAsync());
    }
}
