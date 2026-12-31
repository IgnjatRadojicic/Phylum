using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Domain.Games;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Infrastructure.Tests.Playing;

public sealed class GameClientTests : IDisposable
{
    private readonly TemporaryFolders _temporary = new();
    private readonly SaveKey _account = SaveKey.For(ProfileId.New());
    private readonly List<string> _tickets = [];
    private int _starts;

    public GameClientTests()
    {
        var game = Path.Combine(_temporary.Folders.Programs, "game");
        Directory.CreateDirectory(game);
        File.WriteAllText(Path.Combine(game, "PhylumStart.exe"), "");
    }

    public void Dispose() => _temporary.Dispose();

    [ShellFact]
    public async Task Answers_every_sign_in_with_the_account_and_a_new_ticket()
    {
        var heard = Path.Combine(_temporary.Folders.Programs, "heard");
        // The second question comes on the other output, as with Proton
        Assert.Null(await RunAsync($"""
            echo phylum ready; echo something else
            echo 'phylum ticket?'; read -r answer; echo "$answer" >> {heard}
            echo 'phylum ticket?' >&2; read -r answer; echo "$answer $PHYLUM_PORTS $PHYLUM_PACKET_PORTS" >> {heard}
            """));
        Assert.Equal(1, _starts);
        Assert.Equal([$"{_account.Value} {_tickets[0]}", $"{_account.Value} {_tickets[1]} 80=8081,42127=5 3659=40001"], await File.ReadAllLinesAsync(heard));
    }

    [ShellFact]
    public async Task Hears_the_game_ask_in_the_middle_of_a_line()
    {
        // On Windows the game's own output comes in blocks, and the hook's question lands between two of them
        Assert.Null(await RunAsync("""
            printf 'Searching for font: "Pir'; printf '\nphylum ready\n'; printf 'ulen Rg"\nMovie res'; printf '\nphylum ticket?\n'; read -r answer
            """));
        Assert.Equal(1, _starts);
        Assert.Single(_tickets);
    }

    [ShellFact]
    public async Task Tells_an_unknown_game_from_one_that_does_not_start()
    {
        Assert.Equal(PlayError.OtherGameVersion, await RunAsync("echo phylum other-game; exit 120"));
        Assert.Equal(PlayError.GameDidNotStart, await RunAsync("exit 1"));
        Assert.Equal(PlayError.ProtonMissing, await RunAsync(null));
        Assert.Equal(0, _starts);
    }

    [ShellFact]
    public async Task Shows_the_game_our_packages_only_if_there_are_any()
    {
        var heard = Path.Combine(_temporary.Folders.Programs, "heard");
        Assert.Null(await RunAsync($"echo phylum ready; echo \"$PHYLUM_MORE_DATA.\" >> {heard}"));
        Assert.Null(await RunAsync($"echo phylum ready; echo phylum more-data; echo \"$PHYLUM_MORE_DATA.\" >> {heard}", showsNewItems: true));
        Assert.Equal([".", $"{_temporary.Folders.MoreGameData}."], await File.ReadAllLinesAsync(heard));
    }

    [ShellFact]
    public async Task Does_not_wait_for_what_the_game_leaves_running()
    {
        var game = RunAsync("echo phylum ready; sleep 20 &");
        Assert.Null(await game.WaitAsync(TimeSpan.FromSeconds(10)));
    }

    [ShellFact]
    public async Task Starts_no_second_game_beside_one_that_is_open()
    {
        var closed = Path.Combine(_temporary.Folders.Programs, "closed");
        var first = RunAsync($"echo phylum ready; until [ -e {closed} ]; do sleep .05; done");
        Assert.Equal(PlayError.GameIsOpen, await RunAsync("echo phylum ready"));
        await File.WriteAllTextAsync(closed, "");
        Assert.Null(await first);
        Assert.Null(await RunAsync("echo phylum ready"));
        // One that the launcher does not know of, such as from before it was started
        Assert.Equal(PlayError.GameIsOpen, await RunAsync("echo phylum already-open; exit 122"));
    }

    private Task<PlayError?> RunAsync(string? script, bool showsNewItems = false)
    {
        _temporary.Programs.Game = script;
        return _temporary.Get<IGameClient>().RunAsync(new GameInstallation("game", "5.3.0.103"), new ServerPorts(8081, 5) { MovedLevels = new Dictionary<int, int> { [3659] = 40001 } }, _account, showsNewItems, NewTicket, () => _starts++);
    }

    private Task<SignInTicket> NewTicket()
    {
        var ticket = SignInTicket.New();
        _tickets.Add(ticket.Value);
        return Task.FromResult(ticket);
    }
}
