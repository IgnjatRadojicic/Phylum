using Phylum.Launcher.Application.GameData;
using Phylum.Launcher.Application.Games;
using Phylum.Launcher.Application.Tests.Games;

namespace Phylum.Launcher.Application.Tests.GameData;

public sealed class NewItemsServiceTests
{
    private readonly MemoryNewItemsFile _file = new();
    private readonly MemorySettingsStore _settings = new();
    private readonly MemoryGameFolders _folders = new();
    private readonly GameService _games;
    private readonly NewItemsService _service;

    public NewItemsServiceTests()
    {
        _games = new GameService(_folders, _settings);
        _service = new NewItemsService(_file, _games, _settings);
        _folders.Suggested.Add("steam");
        _folders.Games.Add("steam");
    }

    [Fact]
    public async Task The_setup_adds_the_file_unless_the_player_does_not_want_it()
    {
        await _games.FindAsync();
        Assert.False(await _service.IsDoneAsync(default));
        Assert.Null(await _service.RunAsync(new Progress<double>(), default));
        Assert.True(await _service.IsDoneAsync(default));

        Assert.True(await _service.WantAsync(false));
        Assert.False(_file.IsThere);
        Assert.Null(await _service.RunAsync(new Progress<double>(), default));
        Assert.False(_file.IsThere);
    }

    [Fact]
    public async Task What_cannot_be_done_now_is_remembered_and_stops_nobody()
    {
        await _games.FindAsync();
        _file.IsLocked = true;
        Assert.False(await _service.WantAsync(true));
        Assert.Null(await _service.RunAsync(new Progress<double>(), default));
        _file.IsLocked = false;
        Assert.Null(await _service.RunAsync(new Progress<double>(), default));
        Assert.True(await _service.AreShownAsync());
    }

    [Fact]
    public async Task Without_the_game_there_is_nothing_to_show()
    {
        _file.IsThere = true;
        Assert.False(await _service.AreShownAsync());
        Assert.False(await _service.WantAsync(true));
    }
}
