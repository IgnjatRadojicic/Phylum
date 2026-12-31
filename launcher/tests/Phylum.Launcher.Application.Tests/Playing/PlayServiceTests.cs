using Phylum.Launcher.Application.GameData;
using Phylum.Launcher.Application.Common;
using Phylum.Launcher.Application.Games;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Application.Tests.Games;
using Phylum.Launcher.Domain.Games;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Application.Tests.Playing;

#pragma warning disable CA1001 // The service disposes of the fake server, and a test checks that
public sealed class PlayServiceTests
#pragma warning restore CA1001
{
    private readonly List<PlayStage> _stages = [];
    private readonly FakeServer _server = new();
    private readonly FakeClient _client = new();
    private readonly MemoryNewItemsFile _newItems = new();
    private readonly Profile _profile = Profile.Create(ProfileName.TryCreate("Lunar Raptor", out var name) ? name : throw new InvalidOperationException());

    [Fact]
    public async Task Plays_and_then_lets_the_server_save()
    {
        Assert.Null(await PlayAsync());
        Assert.Equal([PlayStage.StartingServer, PlayStage.StartingGame, PlayStage.Playing, PlayStage.Saving], _stages);
        Assert.Equal((1, true), (_server.Stops, _server.IsDisposed));
        Assert.Equal((_server.Ports, _profile.Save), (_client.Ports, _client.Account));
    }

    [Fact]
    public async Task Tells_the_server_of_each_ticket_before_the_game_gets_it()
    {
        _client.SignIns = 2;  // The second one after a lost connection
        _client.WhenTicket = ticket => Assert.Equal((Player.Of(_profile), ticket), _server.Admitted[^1]);

        Assert.Null(await PlayAsync());
        Assert.Equal(2, _server.Admitted.Select(a => a.Ticket.Value).Distinct().Count());
    }

    [Fact]
    public async Task Stops_the_server_when_the_game_does_not_start()
    {
        _client.Error = PlayError.ProtonMissing;
        Assert.Equal(PlayError.ProtonMissing, await PlayAsync());
        Assert.Equal((1, true), (_server.Stops, _server.IsDisposed));
    }

    [Fact]
    public async Task Disposes_of_the_server_when_something_unexpected_happens()
    {
        _client.WhenTicket = _ => throw new InvalidOperationException();
        await Assert.ThrowsAsync<InvalidOperationException>(PlayAsync);
        Assert.True(_server.IsDisposed);
    }

    [Fact]
    public async Task Says_so_when_the_server_could_not_save()
    {
        _server.Saves = false;
        Assert.Equal(PlayError.ServerBroke, await PlayAsync());
    }

    [Fact]
    public async Task The_server_can_be_ended_while_somebody_still_uses_it()
    {
        using var runner = new ServerRunner(_server);
        await runner.SaveNowAsync();
        Assert.Equal(0, _server.Stops);

        await using var use = (await runner.UseAsync()).Value!;
        await runner.SaveNowAsync();
        Assert.Equal(1, _server.Stops);
        Assert.True(await use.EndAsync());
    }

    [Theory]
    [InlineData(false)]
    [InlineData(true)]
    public async Task Tells_the_server_whether_the_game_shows_the_new_items(bool areShown)
    {
        _newItems.Written = areShown ? (new GameInstallation("steam", "5.3.0.103"), null) : null;
        await PlayAsync();
        Assert.All(_server.Admitted, admitted => Assert.Equal(areShown, admitted.Player.ShowsNewItems));
        Assert.NotEmpty(_server.Admitted);
    }

    [Fact]
    public async Task Does_not_start_the_game_without_a_server()
    {
        _server.Error = PlayError.AlreadyPlaying;
        Assert.Equal(PlayError.AlreadyPlaying, await PlayAsync());
        Assert.Null(_client.Ports);
    }

    [Fact]
    public async Task Does_not_start_the_server_without_the_game()
    {
        var service = new PlayService(new GameService(new MemoryGameFolders(), new MemorySettingsStore()), new ServerRunner(_server), _client, new NewItemsService(_newItems, new GameService(new MemoryGameFolders(), new MemorySettingsStore())));
        Assert.Equal(PlayError.GameNotFound, await service.PlayAsync(_profile, new Stages(_stages)));
        Assert.Empty(_stages);
    }

    private async Task<PlayError?> PlayAsync()
    {
        var folders = new MemoryGameFolders();
        folders.Suggested.Add("steam");
        folders.Games.Add("steam");
        var games = new GameService(folders, new MemorySettingsStore());
        await games.FindAsync();
        return await new PlayService(games, new ServerRunner(_server), _client, new NewItemsService(_newItems, games)).PlayAsync(_profile, new Stages(_stages));
    }

    private sealed class Stages(List<PlayStage> all) : IProgress<PlayStage>
    {
        public void Report(PlayStage value) => all.Add(value);
    }

    private sealed class FakeServer : IGameServer, IServerSession
    {
        public PlayError? Error { get; set; }

        public bool Saves { get; set; } = true;

        public int Stops { get; private set; }

        public bool IsDisposed { get; private set; }

        public List<(Player Player, SignInTicket Ticket)> Admitted { get; } = [];

        public ServerPorts Ports { get; } = new(8081, 42127);

        public Task<bool> AnswersAsync(CancellationToken cancellation) => Task.FromResult(true);

        public void Kill() { }

        public Task Ended { get; } = new TaskCompletionSource().Task;

        public Task<Result<IServerSession, PlayError>> StartAsync(CancellationToken cancellation) =>
            Task.FromResult<Result<IServerSession, PlayError>>(Error is { } error ? error : this);

        public Task AdmitAsync(Player player, SignInTicket ticket)
        {
            Admitted.Add((player, ticket));
            return Task.CompletedTask;
        }

        public IGuestLine OpenLine(System.Net.IPAddress from) => throw new NotSupportedException();

        public Task SayAsync(string text) => Task.CompletedTask;

        public Task MuteAsync(SaveKey save, TimeSpan? length) => Task.CompletedTask;

        public Task<bool> ReleaseAsync(SaveKey save, CancellationToken cancellation) => Task.FromResult(true);

        public Task<bool> StopAsync()
        {
            Stops++;
            return Task.FromResult(Saves);
        }

        public ValueTask DisposeAsync()
        {
            IsDisposed = true;
            return ValueTask.CompletedTask;
        }
    }

    private sealed class FakeClient : IGameClient
    {
        public PlayError? Error { get; set; }

        public int SignIns { get; set; } = 1;

        public Action<SignInTicket> WhenTicket { get; set; } = _ => { };

        public ServerPorts? Ports { get; private set; }

        public SaveKey? Account { get; private set; }

        public PlayError? FindProblem(GameInstallation game) => null;

        public async Task<PlayError?> RunAsync(GameInstallation game, ServerPorts ports, SaveKey account, bool showsNewItems, Func<Task<SignInTicket>> newTicket, Action started)
        {
            (Ports, Account) = (ports, account);
            if (Error is not null)
            {
                return Error;
            }
            started();
            for (var k = 0; k < SignIns; k++)
            {
                WhenTicket(await newTicket());
            }
            return null;
        }
    }
}
