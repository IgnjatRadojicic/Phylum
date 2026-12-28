using System.Runtime.Versioning;
using Phylum.Launcher.Application.Common;
using Phylum.Launcher.Application.Friends;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Domain.Profiles;

[assembly: SupportedOSPlatform("linux")]

namespace Phylum.Server.Tests;

internal sealed class FakeGame(ServerPorts ports) : IServerSession
{
    private readonly TaskCompletionSource _ended = new();

    public bool IsStopped { get; private set; }

    public ServerPorts Ports => ports;

    public Task Ended => _ended.Task;

    public void Crash() => _ended.TrySetResult();

    public bool Hangs { get; set; }

    public bool IsKilled { get; private set; }

    public Task<bool> AnswersAsync(CancellationToken cancellation) => Task.FromResult(!Hangs);

    public void Kill()
    {
        IsKilled = true;
        _ended.TrySetResult();
    }

    public Task AdmitAsync(Player player, SignInTicket ticket) => Task.CompletedTask;

    public IGuestLine OpenLine(System.Net.IPAddress from) => throw new NotSupportedException();

    public Task MuteAsync(SaveKey save, TimeSpan? length) => Task.CompletedTask;

    public Task<bool> ReleaseAsync(SaveKey save, CancellationToken cancellation) => Task.FromResult(true);

    public Task<bool> StopAsync()
    {
        IsStopped = true;
        _ended.TrySetResult();
        return Task.FromResult(true);
    }

    public ValueTask DisposeAsync() => ValueTask.CompletedTask;
}

internal sealed class FakeGames : IGameServer
{
    public static readonly ServerPorts Usual = new(8081, 42127) { Quality = 3660, Levels = [3659, 3661] };

    public List<FakeGame> Started { get; } = [];

    public int Failures { get; set; }

    public ServerPorts Next { get; set; } = Usual;

    public Task<Result<IServerSession, PlayError>> StartAsync(CancellationToken cancellation)
    {
        if (Failures-- > 0)
        {
            return Task.FromResult<Result<IServerSession, PlayError>>(PlayError.ServerDidNotStart);
        }
        var game = new FakeGame(Next);
        Started.Add(game);
        return Task.FromResult<Result<IServerSession, PlayError>>(game);
    }
}

internal sealed class FakeDoors : IFriendDoor
{
    public List<FakeDoor> Opened { get; } = [];

    public HostError? Error { get; set; }

    public Task<Result<IOpenDoor, HostError>> OpenAsync(Profile host, IServerSession server, IEntry entry, CancellationToken cancellation)
    {
        if (Error is { } error)
        {
            return Task.FromResult<Result<IOpenDoor, HostError>>(error);
        }
        var door = new FakeDoor(server);
        Opened.Add(door);
        return Task.FromResult<Result<IOpenDoor, HostError>>(door);
    }
}

internal sealed class FakeDoor(IServerSession server) : IOpenDoor
{
    public IServerSession Server => server;

    public int SentHome { get; private set; }

    /// <summary>Whether the game server still ran when the door closed. Else nobody's progress could be fetched.</summary>
    public bool? ClosedBeforeTheGame { get; private set; }

    public List<Visitor> Here { get; } = [];

    public RouterAnswer Router => RouterAnswer.Open;

    public int Port => 42200;

    public IReadOnlyList<Visitor> Visitors => Here;

    public List<Visitor> Gone { get; } = [];

    public IReadOnlyList<Visitor> Away => Gone;

    public event Action? Changed;

    public System.Net.IPEndPoint? Outside { get; init; } = new(System.Net.IPAddress.Parse("203.0.113.7"), 42200);

    public Task<Invitation> InviteAsync(CancellationToken cancellation) => Task.FromResult(Invitation.Create([new System.Net.IPEndPoint(System.Net.IPAddress.Loopback, Port)], KeyFingerprint.Of(ProfileKey.New().PublicKey.Span), DateTimeOffset.UtcNow.AddHours(1)));

    public Task SendHomeAsync()
    {
        SentHome++;
        Changed?.Invoke();
        return Task.CompletedTask;
    }

    public TimeSpan GoodbyeTakes { get; init; }

    public List<(KeyFingerprint Who, TimeSpan? Length)> Muted { get; } = [];

    public Task MuteAsync(KeyFingerprint visitor, TimeSpan? length)
    {
        Muted.Add((visitor, length));
        return Task.CompletedTask;
    }

    public async Task RemoveAsync(KeyFingerprint visitor)
    {
        await Task.Delay(GoodbyeTakes);
        Here.RemoveAll(one => one.Key == visitor);
        Gone.RemoveAll(one => one.Key == visitor);
    }

    public ValueTask DisposeAsync()
    {
        ClosedBeforeTheGame ??= !server.Ended.IsCompleted;
        return ValueTask.CompletedTask;
    }
}

internal sealed class MemoryProfiles : IProfileStore
{
    private ProfileRoster _roster = new();

    public Task<ProfileRoster> LoadAsync(CancellationToken cancellation) => Task.FromResult(_roster);

    public Task SaveAsync(ProfileRoster roster, CancellationToken cancellation)
    {
        _roster = roster;
        return Task.CompletedTask;
    }
}
