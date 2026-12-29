using System.Net;
using Phylum.Launcher.Application.Common;
using Phylum.Launcher.Application.Friends;
using Phylum.Launcher.Application.Games;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Application.Tests.Games;
using Phylum.Launcher.Application.Tests.Profiles;
using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Domain.Games;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Application.Tests.Friends;

public sealed class JoinServiceTests
{
    private readonly FakeVisits _visits = new();
    private readonly FakeClient _client = new();

    [Fact]
    public async Task A_game_that_cannot_start_does_not_use_up_the_code()
    {
        _client.Problem = PlayError.ProtonMissing;
        Assert.Equal(JoinError.ProtonMissing, await JoinAsync());
        Assert.Equal(0, _visits.Starts);
    }

    [Fact]
    public async Task Giving_up_while_the_host_says_yes_starts_no_game()
    {
        using var giveUp = new CancellationTokenSource();
        _visits.WhenStarted = giveUp.Cancel;
        await Assert.ThrowsAsync<OperationCanceledException>(() => JoinAsync(giveUp.Token));
        Assert.Equal(0, _client.Runs);
        Assert.True(_visits.IsDisposed);
    }

    [Fact]
    public async Task Tells_why_the_game_did_not_run()
    {
        _client.Error = PlayError.OtherGameVersion;
        Assert.Equal(JoinError.OtherGameVersion, await JoinAsync());
        _client.Error = null;
        Assert.Null(await JoinAsync());
    }

    private async Task<JoinError?> JoinAsync(CancellationToken cancellation = default)
    {
        var folders = new MemoryGameFolders();
        folders.Suggested.Add("steam");
        folders.Games.Add("steam");
        var games = new GameService(folders, new MemorySettingsStore());
        await games.FindAsync(cancellation);
        var code = Invitation.Create([new IPEndPoint(IPAddress.Loopback, 42200)], KeyFingerprint.Of(ProfileKey.New().PublicKey.Span), DateTimeOffset.UtcNow.AddHours(1)).ToCode();
        return await new JoinService(games, _visits, _client, TimeProvider.System)
            .JoinAsync(Profile.Create(new FixedName("Tovan").Suggest()), code, new Progress<JoinStage>(), cancellation);
    }

    private sealed class FakeVisits : IFriendVisit
    {
        public int Starts { get; private set; }

        public Action WhenStarted { get; set; } = () => { };

        public bool IsDisposed { get; set; }

        public Task<Result<IVisit, JoinError>> StartAsync(Profile profile, JoinRequest request, IProgress<JoinStage> progress, CancellationToken cancellation)
        {
            Starts++;
            WhenStarted();
            return Task.FromResult<Result<IVisit, JoinError>>(new FakeVisit(this));
        }

        public Task<bool> IsOpenAsync(Profile profile, FriendEntry host, CancellationToken cancellation) => Task.FromResult(true);
    }

    private sealed class FakeVisit(FakeVisits visits) : IVisit
    {
        public ServerPorts Ports { get; } = new(8081, 42127);

        public SaveKey Account { get; } = SaveKey.For(ProfileId.New());

        public Task<SignInTicket> NewTicketAsync() => Task.FromResult(SignInTicket.New());

        public Task<bool> LeaveAsync() => Task.FromResult(true);

        public ValueTask DisposeAsync()
        {
            visits.IsDisposed = true;
            return ValueTask.CompletedTask;
        }
    }

    private sealed class FakeClient : IGameClient
    {
        public PlayError? Problem { get; set; }

        public PlayError? Error { get; set; }

        public int Runs { get; private set; }

        public PlayError? FindProblem(GameInstallation game) => Problem;

        public Task<PlayError?> RunAsync(GameInstallation game, ServerPorts ports, SaveKey account, Func<Task<SignInTicket>> newTicket, Action started)
        {
            Runs++;
            return Task.FromResult(Error);
        }
    }
}
