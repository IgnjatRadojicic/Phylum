using System.Collections.Concurrent;
using System.Net;
using System.Net.Sockets;
using System.Xml.Linq;
using Microsoft.Extensions.Logging;
using Phylum.Launcher.Application.Friends;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Launcher.Infrastructure.Friends;
using Phylum.Launcher.Infrastructure.Playing;

namespace Phylum.Launcher.Infrastructure.Tests.Friends;

/// <summary>Two launchers with their own folders, on one computer, over a real connection. Only the game and the server are missing.</summary>
public sealed class VisitTests : IAsyncLifetime, IDisposable
{
    private readonly TemporaryFolders _host = new(), _home = new();
    private readonly CancellationTokenSource _stop = new(TimeSpan.FromSeconds(60));
    private readonly SilentServer _server = new();
    private readonly List<Visitor> _asked = [];
    private readonly Profile _hostProfile = Profile.Create(Name("Lunar Raptor")), _friend = Profile.Create(Name("Silver Gecko")) with { Picture = ProfilePicture.All[5] };
    private readonly int _levelPort;
    private readonly TestLog _log;
    private bool _answer = true;
    private IOpenDoor _door = null!;

    public VisitTests(Xunit.Abstractions.ITestOutputHelper output)
    {
        _log = new TestLog(output);
        using var probe = new UdpClient(new IPEndPoint(IPAddress.Loopback, 0));
        _levelPort = ((IPEndPoint)probe.Client.LocalEndPoint!).Port;
    }

    private static ProfileName Name(string text) => ProfileName.TryCreate(text, out var name) ? name : throw new InvalidOperationException(text);

    public async Task InitializeAsync() => _door = await OpenAsync();

    public async Task DisposeAsync() => await _door.DisposeAsync();

    public void Dispose()
    {
        _host.Dispose();
        _home.Dispose();
        _server.Dispose();
        _stop.Dispose();
    }

    private async Task<IOpenDoor> OpenAsync() => (await new FriendDoor(_host.Folders, _host.Get<ISaveStore>(), new NoRouter(), TimeProvider.System, new TestLogger<FriendDoor>(_log)) { Networks = IPAddress.Loopback, UsualPort = 0 }.OpenAsync(_hostProfile, _server, (visitor, _) =>
    {
        _asked.Add(visitor);
        return Task.FromResult(_answer);
    }, _stop.Token)).Value!;

    private Task<Phylum.Launcher.Application.Common.Result<IVisit, JoinError>> VisitAsync(Invitation invitation) =>
        new FriendVisit(_home.Folders, _home.Get<SavesLock>(), _home.Get<ISaveStore>(), new TestLogger<FriendVisit>(_log)) { LevelPort = _levelPort }
            .StartAsync(_friend, invitation, new Progress<JoinStage>(), _stop.Token);

    private string AtHome => _home.SavePath(_friend.Save.Value);

    private string AtHost => _host.SavePath(SaveKey.ForFriend(KeyFingerprint.Of(_friend.Key.PublicKey.Span)).Value);

    private void HaveProgress(string id = "77")
    {
        _home.AddServerSave(_friend.Save.Value, "Silver Gecko");
        var save = XElement.Load(AtHome);
        save.Element("account")!.Add(new XElement("id", id));
        save.Add(new XElement("contacts", new XElement("friends", "old friend")));
        save.Save(AtHome);
    }

    /// <summary>What the host's server does when the friend wins levels there.</summary>
    private void WinLevels(int levels)
    {
        var save = XElement.Load(AtHost);
        save.Element("account")!.Element("chain_progression")!.Value = $"{levels}";
        save.Element("contacts")?.SetValue("somebody at the host's");
        save.Save(AtHost);
    }

    [Fact]
    public async Task Heroes_go_there_and_come_back_with_what_they_won()
    {
        HaveProgress();
        var start = await VisitAsync(_door.Invite());
        Assert.Null(start.Error);
        await using var visit = start.Value!;

        var asked = Assert.Single(_asked);
        Assert.Equal((Name("Silver Gecko"), _friend.Picture), (asked.Name, asked.Picture));
        Assert.Equal(KeyFingerprint.Of(_friend.Key.PublicKey.Span), asked.Key);
        await WaitUntilAsync(() => _door.Visitors.Count == 1 && File.Exists(AtHost));
        var there = XElement.Load(AtHost);
        Assert.Equal("", there.Element("password")!.Value);
        Assert.NotEqual("77", there.Element("account")!.Element("id")!.Value);

        var ticket = await visit.NewTicketAsync();
        var (player, admitted) = Assert.Single(_server.Admitted);
        Assert.Equal(ticket.Value, admitted.Value);
        Assert.Equal((visit.Account, _friend.Name), (player.Save, player.Name));

        WinLevels(12);
        Assert.True(await visit.LeaveAsync());

        var here = XElement.Load(AtHome);
        Assert.Equal("12", here.Element("account")!.Element("chain_progression")!.Value);
        Assert.Equal("77", here.Element("account")!.Element("id")!.Value);
        Assert.Equal("old friend", here.Element("contacts")!.Value);
        Assert.Single(Directory.GetFiles(Path.Combine(_home.Folders.Data, "before-visit")));
        await WaitUntilAsync(() => _door.Visitors.Count == 0);
    }

    [Fact]
    public async Task A_friends_heroes_do_not_become_a_profile_of_the_host()
    {
        HaveProgress();
        await using var visit = (await VisitAsync(_door.Invite())).Value!;
        await WaitUntilAsync(() => File.Exists(AtHost));

        Assert.Empty(await _host.Get<ProfileService>().AdoptSavesAsync());
    }

    [Fact]
    public async Task A_code_lets_one_in_once()
    {
        var invitation = _door.Invite();
        await using (var visit = (await VisitAsync(invitation)).Value!)
        {
        }
        var other = Profile.Create(Name("Stranger"));

        var second = await new FriendVisit(_home.Folders, _home.Get<SavesLock>(), _home.Get<ISaveStore>(), new TestLogger<FriendVisit>(_log)) { LevelPort = _levelPort }
            .StartAsync(other, invitation, new Progress<JoinStage>(), _stop.Token);

        Assert.Equal(JoinError.OldCode, second.Error);
        Assert.Single(_asked);
    }

    [Fact]
    public async Task The_host_can_say_no()
    {
        _answer = false;
        var invitation = _door.Invite();

        Assert.Equal(JoinError.HostSaidNo, (await VisitAsync(invitation)).Error);
        Assert.Equal(JoinError.OldCode, (await VisitAsync(invitation)).Error);
        Assert.False(File.Exists(AtHost));
        Assert.Empty(_door.Visitors);
    }

    [Fact]
    public async Task What_was_won_before_the_line_broke_is_there_when_they_come_back()
    {
        HaveProgress();
        var invitation = _door.Invite();
        await using (var visit = (await VisitAsync(invitation)).Value!)
        {
            await WaitUntilAsync(() => File.Exists(AtHost));
            WinLevels(9);
            // Disposed of without a goodbye, as when the line breaks
        }
        await WaitUntilAsync(() => _door.Visitors.Count == 0);
        Assert.Equal("7", XElement.Load(AtHome).Element("account")!.Element("chain_progression")!.Value);

        await using var again = (await VisitAsync(invitation)).Value!;
        Assert.Single(_asked);  // Not asked a second time
        Assert.True(await again.LeaveAsync());

        Assert.Equal("9", XElement.Load(AtHome).Element("account")!.Element("chain_progression")!.Value);
    }

    [Fact]
    public async Task What_they_won_elsewhere_meanwhile_counts()
    {
        HaveProgress();
        var invitation = _door.Invite();
        await using (var visit = (await VisitAsync(invitation)).Value!)
        {
            Assert.True(await visit.LeaveAsync());
        }
        var save = XElement.Load(AtHome);
        save.Element("account")!.Element("chain_progression")!.Value = "20";
        save.Save(AtHome);

        await using var again = (await VisitAsync(invitation)).Value!;
        await WaitUntilAsync(() => XElement.Load(AtHost).Element("account")!.Element("chain_progression")!.Value == "20");
    }

    [Fact]
    public async Task When_the_host_closes_everybody_gets_their_progress_first()
    {
        HaveProgress();
        await using var visit = (await VisitAsync(_door.Invite())).Value!;
        await WaitUntilAsync(() => File.Exists(AtHost));
        WinLevels(15);

        await _door.DisposeAsync();

        Assert.Equal("15", XElement.Load(AtHome).Element("account")!.Element("chain_progression")!.Value);
    }

    [Fact]
    public async Task Who_plays_already_cannot_visit()
    {
        using var playing = _home.Get<SavesLock>().TryTake();

        Assert.Equal(JoinError.AlreadyPlaying, (await VisitAsync(_door.Invite())).Error);
    }

    private async Task WaitUntilAsync(Func<bool> isSo)
    {
        while (!isSo())
        {
            await Task.Delay(20, _stop.Token);
        }
    }

    private sealed class SilentServer : IServerSession, IDisposable
    {
        private readonly TcpListener _listener = new(IPAddress.Loopback, 0);

        public SilentServer() => _listener.Start();

        public ConcurrentBag<(Player Player, SignInTicket Ticket)> Admitted { get; } = [];

        public ServerPorts Ports => new(((IPEndPoint)_listener.LocalEndpoint).Port, ((IPEndPoint)_listener.LocalEndpoint).Port) { Connections = [((IPEndPoint)_listener.LocalEndpoint).Port], Quality = 9 };

        public Task AdmitAsync(Player player, SignInTicket ticket)
        {
            Admitted.Add((player, ticket));
            return Task.CompletedTask;
        }

        public Task<bool> StopAsync() => Task.FromResult(true);

        public ValueTask DisposeAsync() => ValueTask.CompletedTask;

        public void Dispose() => _listener.Dispose();
    }

    /// <summary>What both launchers write into their logs, shown when a test fails.</summary>
    private sealed class TestLog(Xunit.Abstractions.ITestOutputHelper output)
    {
        public void Write(string text)
        {
            try
            {
                output.WriteLine($"{TimeProvider.System.GetUtcNow():ss.fff} {text}");
            }
            catch (InvalidOperationException)
            {
                // The test is over
            }
        }
    }

    private sealed class TestLogger<T>(TestLog log) : ILogger<T>
    {
        public IDisposable? BeginScope<TState>(TState state) where TState : notnull => null;

        public bool IsEnabled(LogLevel logLevel) => true;

        public void Log<TState>(LogLevel logLevel, EventId eventId, TState state, Exception? exception, Func<TState, Exception?, string> formatter) =>
            log.Write($"{typeof(T).Name}: {formatter(state, exception)} {exception}");
    }
}
