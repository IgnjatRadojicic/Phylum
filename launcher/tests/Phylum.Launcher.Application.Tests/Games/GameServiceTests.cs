using Phylum.Launcher.Application.Games;

namespace Phylum.Launcher.Application.Tests.Games;

public sealed class GameServiceTests
{
    private static readonly string Game = Path.Combine(Path.GetTempPath(), "games", "Darkspore");

    private readonly MemoryGameFolders _folders = new();
    private readonly MemorySettingsStore _settings = new();
    private readonly GameService _service;

    public GameServiceTests() => _service = new GameService(_folders, _settings);

    [Fact]
    public async Task Remembers_the_first_game_it_finds()
    {
        _folders.Suggested.AddRange(["empty", "first", "second"]);
        _folders.Games.UnionWith(["first", "second"]);

        Assert.Equal("first", (await _service.FindAsync()).Value?.Folder);
        Assert.Equal("first", _settings.Settings.GameFolder);
    }

    [Fact]
    public async Task Knows_no_game_at_first() => Assert.Null(await _service.GetAsync());

    [Fact]
    public async Task Forgets_a_game_that_was_removed()
    {
        _folders.Games.Add(Game);
        await _service.ChooseAsync(Game);
        _folders.Games.Clear();

        Assert.Null(await _service.GetAsync());
    }

    [Theory]
    [InlineData("")]
    [InlineData("DarksporeBin")]
    [InlineData("Data/")]
    public async Task Takes_the_game_folder_or_one_inside_it(string inside)
    {
        _folders.Games.Add(Game);

        Assert.Equal(Game, (await _service.ChooseAsync(Path.Combine(Game, inside))).Value?.Folder);
        Assert.Equal(Game, _settings.Settings.GameFolder);
    }

    [Fact]
    public async Task A_wrong_choice_leaves_the_known_game_alone()
    {
        _folders.Games.Add(Game);
        await _service.ChooseAsync(Game);

        Assert.Equal(GameError.NotTheGame, (await _service.ChooseAsync(Path.GetTempPath())).Error);
        Assert.Equal(Game, _settings.Settings.GameFolder);
    }
}
