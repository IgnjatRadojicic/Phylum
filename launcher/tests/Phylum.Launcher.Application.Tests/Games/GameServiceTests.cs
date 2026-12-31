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

    [Fact]
    public async Task A_later_game_is_never_the_one_to_play_with()
    {
        _folders.Suggested.AddRange(["later", "steam"]);
        _folders.LaterGames.Add("later");
        Assert.Equal(GameError.LaterGame, (await _service.FindAsync()).Error);
        Assert.Null(await _service.GetAsync());

        _folders.Games.Add("steam");
        Assert.Equal("steam", (await _service.FindAsync()).Value?.Folder);
        await _service.FindLaterAsync();
        Assert.Equal(("steam", "later"), ((await _service.GetAsync())?.Folder, (await _service.GetLaterAsync())?.Folder));
    }

    [Fact]
    public async Task A_later_game_that_the_player_shows_is_remembered_beside_the_other()
    {
        _folders.Games.Add(Game);
        _folders.LaterGames.Add("later");
        await _service.ChooseAsync(Game);
        Assert.Equal(GameError.LaterGame, (await _service.ChooseAsync("later")).Error);
        Assert.Equal((Game, "later"), (_settings.Settings.GameFolder, _settings.Settings.LaterGameFolder));
    }

    [Fact]
    public async Task A_later_game_taken_for_the_one_to_play_with_is_not_used_any_more()
    {
        _settings.Settings = _settings.Settings with { GameFolder = "later" }; // By a launcher that did not know the difference
        _folders.LaterGames.Add("later");
        Assert.Null(await _service.GetAsync());

        _folders.Suggested.Add("steam");
        _folders.Games.Add("steam");
        await _service.FindAsync();
        Assert.Equal(("steam", "later"), (_settings.Settings.GameFolder, _settings.Settings.LaterGameFolder)); // Its looks are not lost
    }

    [Fact]
    public async Task A_later_game_in_a_folder_of_the_players_own_is_not_called_missing()
    {
        _folders.LaterGames.Add("elsewhere");
        await _service.ChooseAsync("elsewhere");
        Assert.Equal(GameError.LaterGame, (await _service.FindAsync()).Error);
    }
}
