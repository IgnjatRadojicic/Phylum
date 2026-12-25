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
    private readonly CancellationTokenSource _stop = new(TimeSpan.FromSeconds(80));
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
        new FriendVisit(_home.Folders, _home.Get<SavesLock>(), _home.Get<LeftoverServers>(), _home.Get<ISaveStore>(), new TestLogger<FriendVisit>(_log)) { LevelPort = _levelPort }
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

        var second = await new FriendVisit(_home.Folders, _home.Get<SavesLock>(), _home.Get<LeftoverServers>(), _home.Get<ISaveStore>(), new TestLogger<FriendVisit>(_log)) { LevelPort = _levelPort }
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

    [Fact]
    public async Task What_the_server_had_not_saved_yet_comes_home_too()
    {
        HaveProgress();
        await using var visit = (await VisitAsync(_door.Invite())).Value!;
        await WaitUntilAsync(() => File.Exists(AtHost));
        _server.WhenReleased = () => WinLevels(17);

        Assert.True(await visit.LeaveAsync());

        Assert.Equal("17", XElement.Load(AtHome).Element("account")!.Element("chain_progression")!.Value);
    }

    [Fact]
    public async Task What_the_server_remembers_of_an_earlier_visit_does_not_win_over_newer_progress()
    {
        HaveProgress();
        var invitation = _door.Invite();
        await using (var visit = (await VisitAsync(invitation)).Value!)
        {
            await WaitUntilAsync(() => File.Exists(AtHost));
        }
        await WaitUntilAsync(() => _door.Visitors.Count == 0);
        SetLevels(AtHome, 30);
        _server.WhenReleased = () => WinLevels(7);  // The old state, written late

        await using var again = (await VisitAsync(invitation)).Value!;
        await WaitUntilAsync(() => _door.Visitors.Count == 1);
        _server.WhenReleased = null;
        Assert.True(await again.LeaveAsync());

        Assert.Equal("30", XElement.Load(AtHome).Element("account")!.Element("chain_progression")!.Value);
    }

    [Fact]
    public async Task News_that_arrived_without_our_hearing_of_it_do_not_turn_the_clock_back()
    {
        HaveProgress();
        var invitation = _door.Invite();
        await using (var visit = (await VisitAsync(invitation)).Value!)
        {
            await WaitUntilAsync(() => File.Exists(AtHost));
            WinLevels(9);
            Assert.True(await visit.LeaveAsync());
        }
        await WaitUntilAsync(() => _door.Visitors.Count == 0);
        WinLevels(11);  // Won before the line broke, and never sent

        await using var again = (await VisitAsync(invitation)).Value!;
        Assert.True(await again.LeaveAsync());

        Assert.Equal("11", XElement.Load(AtHome).Element("account")!.Element("chain_progression")!.Value);
    }

    [Fact]
    public async Task A_lost_copy_at_the_hosts_does_not_empty_the_friends_progress()
    {
        HaveProgress();
        var invitation = _door.Invite();
        await using (var visit = (await VisitAsync(invitation)).Value!)
        {
            Assert.True(await visit.LeaveAsync());
        }
        await WaitUntilAsync(() => _door.Visitors.Count == 0);
        File.Delete(AtHost);

        await using var again = (await VisitAsync(invitation)).Value!;
        await WaitUntilAsync(() => File.Exists(AtHost));

        Assert.Equal("7", XElement.Load(AtHost).Element("account")!.Element("chain_progression")!.Value);
    }

    [Fact]
    public async Task Nonsense_from_a_stranger_does_not_keep_the_door_from_closing()
    {
        var host = System.Security.Cryptography.SHA256.HashData(_hostProfile.Key.PublicKey.Span);
        await using var link = (await Quic.QuicLink.ConnectAsync(new Quic.PeerIdentity(ProfileKey.New().ToArray()), new IPEndPoint(IPAddress.Loopback, _door.Port), host, _stop.Token))!;
        await using var stream = await link.OpenStreamAsync(_stop.Token);
        await stream.WriteAsync(new byte[] { 1, 0, 0, 0, 3, (byte)'{', (byte)'x', (byte)'}' }, _stop.Token);
        Assert.Equal(0, await stream.ReadAsync(new byte[1], _stop.Token).AsTask().ContinueWith(read => read.IsFaulted ? 0 : read.Result, TaskScheduler.Default));

        await _door.DisposeAsync().AsTask().WaitAsync(TimeSpan.FromSeconds(10));
    }

    [Fact]
    public async Task Who_says_hello_and_nothing_more_is_still_sent_away()
    {
        var host = System.Security.Cryptography.SHA256.HashData(_hostProfile.Key.PublicKey.Span);
        await using var link = (await Quic.QuicLink.ConnectAsync(new Quic.PeerIdentity(ProfileKey.New().ToArray()), new IPEndPoint(IPAddress.Loopback, _door.Port), host, _stop.Token))!;
        await using var stream = await link.OpenStreamAsync(_stop.Token);
        using var wire = new Wire(stream);
        await wire.SendAsync(new Hello(Wire.Version, "Quiet One", null, _door.Invite().Secret.ToArray(), new byte[32], null), _stop.Token);
        Assert.Equal(AnswerKind.Welcome, (await wire.ReceiveAnswerAsync(_stop.Token)).Kind);

        // The progress it should send never comes
        await _door.DisposeAsync().AsTask().WaitAsync(TimeSpan.FromSeconds(50));

        Assert.Empty(_door.Visitors);
    }

    private static void SetLevels(string path, int levels)
    {
        var save = XElement.Load(path);
        save.Element("account")!.Element("chain_progression")!.Value = $"{levels}";
        save.Save(path);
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

        public ConcurrentBag<SaveKey> Released { get; } = [];

        /// <summary>What the server still had in memory and writes when it lets go.</summary>
        public Action? WhenReleased { get; set; }

        public Task<bool> ReleaseAsync(SaveKey save, CancellationToken cancellation)
        {
            Released.Add(save);
            WhenReleased?.Invoke();
            return Task.FromResult(true);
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
