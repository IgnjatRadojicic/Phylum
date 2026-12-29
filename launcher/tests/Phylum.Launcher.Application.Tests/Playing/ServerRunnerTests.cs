using Phylum.Launcher.Application.Common;
using Phylum.Launcher.Application.Friends;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Application.Tests.Playing;

public sealed class ServerRunnerTests : IDisposable
{
    private readonly Servers _servers = new();
    private readonly ServerRunner _runner;

    public ServerRunnerTests() => _runner = new ServerRunner(_servers);

    public void Dispose() => _runner.Dispose();

    private async Task<ServerUse> UseAsync() => (await _runner.UseAsync()).Value!;

    [Fact]
    public async Task Game_and_door_share_one_server_until_both_are_done()
    {
        var (door, game) = (await UseAsync(), await UseAsync());
        Assert.Single(_servers.Started);

        Assert.True(await game.EndAsync());
        Assert.False(_servers.Started[0].Ended.IsCompleted);
        Assert.True(await door.EndAsync());
        Assert.True(_servers.Started[0].Ended.IsCompleted);
    }

    [Fact]
    public async Task A_server_that_has_crashed_is_told_and_not_used_again()
    {
        var (door, game) = (await UseAsync(), await UseAsync());
        _servers.Started[0].Crash();

        Assert.False(await game.EndAsync());
        var next = await UseAsync();

        Assert.Equal(2, _servers.Started.Count);
        Assert.Same(_servers.Started[1], next.Session);
        Assert.True(_servers.Started[0].IsDisposed);  // Else it would keep the saves
        Assert.False(await door.EndAsync());
        Assert.False(_servers.Started[1].Ended.IsCompleted);
        Assert.True(await next.EndAsync());
    }

    [Fact]
    public async Task When_the_server_crashes_the_door_closes_and_tells_so()
    {
        var door = new Door();
        var open = new OpenServer(await UseAsync(), door);
        var broke = new TaskCompletionSource();
        open.Broke += broke.SetResult;

        _servers.Started[0].Crash();

        await broke.Task.WaitAsync(TimeSpan.FromSeconds(5));
        Assert.Equal(1, door.Closed);
        await open.DisposeAsync();
        Assert.Equal(1, door.Closed);
    }

    [Fact]
    public async Task Who_listens_only_after_the_crash_hears_of_it_too()
    {
        var open = new OpenServer(await UseAsync(), new Door());
        var first = new TaskCompletionSource();
        open.Broke += first.SetResult;
        _servers.Started[0].Crash();
        await first.Task.WaitAsync(TimeSpan.FromSeconds(5));

        var heard = 0;
        open.Broke += () => ++heard;

        Assert.Equal(1, heard);
    }

    [Fact]
    public async Task A_door_that_is_closed_on_purpose_has_not_broken()
    {
        var open = new OpenServer(await UseAsync(), new Door());
        open.Broke += () => Assert.Fail("Nothing broke.");

        await open.DisposeAsync();

        Assert.True(_servers.Started[0].Ended.IsCompleted);
        await Task.Delay(50);
    }

    private sealed class Servers : IGameServer
    {
        public List<Session> Started { get; } = [];

        public Task<Result<IServerSession, PlayError>> StartAsync(CancellationToken cancellation)
        {
            Started.Add(new Session());
            return Task.FromResult<Result<IServerSession, PlayError>>(Started[^1]);
        }
    }

    private sealed class Session : IServerSession
    {
        private readonly TaskCompletionSource _ended = new(TaskCreationOptions.RunContinuationsAsynchronously);
        private bool _hasCrashed;

        public bool IsDisposed { get; private set; }

        public ServerPorts Ports { get; } = new(8081, 42127);

        public Task Ended => _ended.Task;

        public void Crash()
        {
            _hasCrashed = true;
            _ended.TrySetResult();
        }

        public Task<bool> AnswersAsync(CancellationToken cancellation) => Task.FromResult(true);

        public void Kill() => Crash();

        public Task AdmitAsync(Player player, SignInTicket ticket) => Task.CompletedTask;

        public IGuestLine OpenLine(System.Net.IPAddress from) => throw new NotSupportedException();

        public Task SayAsync(string text) => Task.CompletedTask;

        public Task MuteAsync(SaveKey save, TimeSpan? length) => Task.CompletedTask;

        public Task<bool> ReleaseAsync(SaveKey save, CancellationToken cancellation) => Task.FromResult(true);

        public Task<bool> StopAsync()
        {
            _ended.TrySetResult();
            return Task.FromResult(!_hasCrashed);
        }

        public ValueTask DisposeAsync()
        {
            IsDisposed = true;
            return ValueTask.CompletedTask;
        }
    }

    private sealed class Door : IOpenDoor
    {
        public int Closed { get; private set; }

        public RouterAnswer Router => RouterAnswer.Open;

        public int Port => 42200;

        public IReadOnlyList<Visitor> Visitors => [];

        public IReadOnlyList<Visitor> Away => [];

        public IReadOnlyList<FleetInfo> Fleets => [];

        public event Action? Changed;

        public System.Net.IPEndPoint? Outside => null;

        public Task<Invitation> InviteAsync(CancellationToken cancellation) => throw new NotSupportedException();

        public Task SendHomeAsync(IServerSession server) => Task.CompletedTask;

        public Task<IReadOnlyList<string>> SayAsync(string text) => Task.FromResult<IReadOnlyList<string>>([]);

        public Task MuteAsync(KeyFingerprint visitor, TimeSpan? length) => Task.CompletedTask;

        public bool HasCode => false;

        public Task RemoveAsync(KeyFingerprint visitor, string? why) => Task.CompletedTask;

        public ValueTask DisposeAsync()
        {
            ++Closed;
            Changed?.Invoke();
            return ValueTask.CompletedTask;
        }
    }
}
