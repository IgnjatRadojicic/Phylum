using Phylum.Launcher.Application.GameData;
using Phylum.Launcher.Application.Games;
using Phylum.Launcher.Application.Tests.Games;

namespace Phylum.Launcher.Application.Tests.GameData;

public sealed class NewItemsServiceTests
{
    private readonly MemoryNewItemsFile _file = new();
    private readonly MemoryGameFolders _folders = new();
    private readonly GameService _games;
    private readonly NewItemsService _service;

    public NewItemsServiceTests()
    {
        _games = new GameService(_folders, new MemorySettingsStore());
        _service = new NewItemsService(_file, _games);
        _folders.Suggested.Add("steam");
        _folders.Games.Add("steam");
    }

    [Fact]
    public async Task The_setup_makes_it_once()
    {
        await _games.FindAsync();
        Assert.False(await _service.IsDoneAsync(default));
        Assert.Null(await _service.RunAsync(new Progress<double>(), default));
        Assert.True(await _service.IsDoneAsync(default));
        Assert.True(await _service.AreShownAsync(_file.Written!.Value.Game));
    }

    [Fact]
    public async Task A_later_game_that_turns_up_gives_its_looks()
    {
        await _games.FindAsync();
        await _service.RunAsync(new Progress<double>(), default);
        _folders.SuggestedForLater.Add("later");
        _folders.LaterGames.Add("later");
        Assert.False(await _service.IsDoneAsync(default));
        await _service.RunAsync(new Progress<double>(), default);
        Assert.Equal("later", _file.Written?.Later?.Folder);
        Assert.True(await _service.IsDoneAsync(default));

        _folders.LaterGames.Clear(); // It was uninstalled
        Assert.False(await _service.IsDoneAsync(default));
    }

    [Fact]
    public async Task What_does_not_fit_any_more_is_made_again_before_a_game_starts()
    {
        await _games.FindAsync();
        var game = (await _games.GetAsync())!;
        Assert.True(await _service.PrepareAsync(game));
        Assert.True(await _service.AreShownAsync(game));
        _file.Written = null; // Steam has repaired the game
        Assert.True(await _service.PrepareAsync(game));
        (_file.Written, _file.Fails) = (null, true);
        Assert.False(await _service.PrepareAsync(game));
    }

    [Fact]
    public async Task What_cannot_be_written_stops_nobody()
    {
        await _games.FindAsync();
        _file.Fails = true;
        Assert.Null(await _service.RunAsync(new Progress<double>(), default));
        Assert.False(await _service.AreShownAsync((await _games.GetAsync())!));
    }

    [Fact]
    public async Task Without_the_game_there_is_nothing_to_make()
    {
        Assert.True(await _service.IsDoneAsync(default));
        Assert.Null(await _service.RunAsync(new Progress<double>(), default));
        Assert.Null(_file.Written);
    }
}
