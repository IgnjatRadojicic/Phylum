using Microsoft.Extensions.Hosting;
using Microsoft.Extensions.Logging.Abstractions;
using Phylum.Launcher.Application.Friends;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Infrastructure;

namespace Phylum.Server.Tests;

public sealed class GameHostTests : IDisposable
{
    private readonly FakeGames _games = new();
    private readonly FakeDoors _doors = new();
    private readonly OpenedDoor _opened = new();
    private readonly Life _life = new();
    private readonly GameHost _host;
    private readonly Quick _quick = new();
    private readonly LauncherFolders _folders = new(Path.Combine(Path.GetTempPath(), "phylum-none"), Path.Combine(Path.GetTempPath(), "phylum-none"), Path.GetTempPath());

    public GameHostTests() => _host = new GameHost(_games, _doors, new ServerIdentity(new MemoryProfiles(), new ServerOptions()), new InvitedFriends((_, _) => Task.FromResult(true), TimeProvider.System), _opened, new Restarts(TimeProvider.System), new Pulse(_quick), new CrashLogs(_folders, TimeProvider.System), TimeProvider.System, _life, NullLogger<GameHost>.Instance);

    public void Dispose()
    {
        _host.Dispose();
        _life.Dispose();
        Environment.ExitCode = 0;
    }

    private static async Task Until(Func<bool> isSo)
    {
        for (var i = 0; !isSo(); ++i)
        {
            Assert.True(i < 500, "It never came to that.");
            await Task.Delay(20);
        }
    }

    [Fact]
    public async Task At_the_end_everybody_gets_their_progress_before_the_game_server_stops()
    {
        await _host.StartAsync(default);
        await Until(() => _opened.Now is not null);

        await _host.StopAsync(default);

        Assert.True(_doors.Opened.Single().ClosedBeforeTheGame);
        Assert.True(_games.Started.Single().IsStopped);
        Assert.Null(_opened.Now);
    }

    [Fact]
    public async Task After_a_crash_the_game_server_starts_again_behind_the_same_door()
    {
        await _host.StartAsync(default);
        await Until(() => _opened.Now is not null);

        _games.Started[0].Crash();
        await Until(() => _games.Started.Count == 2 && _doors.Opened[0].Running.Count == 1);

        var door = Assert.Single(_doors.Opened);
        Assert.Equal([_games.Started[0]], door.SentHome);
        Assert.Same(_games.Started[1], door.Server);
        await _host.StopAsync(default);
        Assert.True(_games.Started[1].IsStopped);
        Assert.True(door.ClosedBeforeTheGame);
    }

    [Fact]
    public async Task A_game_server_on_other_ports_is_behind_the_same_door()
    {
        await _host.StartAsync(default);
        await Until(() => _opened.Now is not null);

        _games.Next = FakeGames.Usual with { Levels = [3700] };
        _games.Started[0].Crash();
        await Until(() => _games.Started.Count == 2 && _doors.Opened[0].Running.Count == 1);

        Assert.Equal([3700], Assert.Single(_doors.Opened).Server.Ports.Levels);
        await _host.StopAsync(default);
        Assert.All(_games.Started.Skip(1), game => Assert.True(game.IsStopped));
    }

    [Fact]
    public async Task A_game_server_that_does_not_start_is_tried_again()
    {
        _games.Failures = 1;

        await _host.StartAsync(default);

        await Until(() => _opened.Now is not null);
        await _host.StopAsync(default);
    }

    [Fact]
    public async Task Without_a_door_the_program_ends_and_says_that_it_failed()
    {
        _doors.Error = HostError.NoEncryption;

        await _host.StartAsync(default);

        await Until(() => _life.HasEnded);
        Assert.Equal(1, Environment.ExitCode);
        Assert.True(_games.Started.Single().IsStopped);
    }

    [Fact]
    public async Task A_game_server_that_hangs_is_ended_by_force_and_starts_again()
    {
        await _host.StartAsync(default);
        await Until(() => _opened.Now is not null);

        _games.Started[0].Hangs = true;
        await Until(() => _games.Started.Count == 2);

        Assert.True(_games.Started[0].IsKilled);
        Assert.Equal([_games.Started[0]], Assert.Single(_doors.Opened).SentHome);
        await _host.StopAsync(default);
        Assert.False(_games.Started[1].IsKilled);
    }

    [Fact]
    public async Task When_one_fleet_crashes_the_others_go_on()
    {
        (_games.MostAtOnce, _games.Coming) = (5, 3);
        await _host.StartAsync(default);
        await Until(() => _opened.Now is not null && _doors.Opened[0].Running.Count == 3);
        var door = _doors.Opened[0];

        _games.Started[1].Crash();
        await Until(() => door.Running.Count == 2);
        _games.Coming = 4;  // It comes back
        await Until(() => door.Running.Count == 3);

        Assert.Equal([_games.Started[1]], door.SentHome);
        Assert.Equal([_games.Started[0], _games.Started[2], _games.Started[3]], door.Running.Select(fleet => fleet.Session));
        Assert.Equal([1, 3, 4], door.Running.Select(fleet => fleet.Id));  // Not the number of the one that crashed
        await _host.StopAsync(default);
        Assert.True(door.ClosedBeforeTheGame);
        Assert.All(_games.Started.Where((_, i) => i != 1), game => Assert.True(game.IsStopped));
    }

    /// <summary>A clock whose waits are a thousand times shorter.</summary>
    private sealed class Quick : TimeProvider
    {
        public override ITimer CreateTimer(TimerCallback callback, object? state, TimeSpan dueTime, TimeSpan period) =>
            base.CreateTimer(callback, state, dueTime > TimeSpan.Zero ? dueTime / 1000 : dueTime, period);
    }

    private sealed class Life : IHostApplicationLifetime, IDisposable
    {
        private readonly CancellationTokenSource _none = new();

        public bool HasEnded { get; private set; }

        public CancellationToken ApplicationStarted => _none.Token;
        public CancellationToken ApplicationStopping => _none.Token;
        public CancellationToken ApplicationStopped => _none.Token;

        public void StopApplication() => HasEnded = true;

        public void Dispose() => _none.Dispose();
    }
}
