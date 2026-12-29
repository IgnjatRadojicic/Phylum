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
public sealed partial class VisitTests : IAsyncLifetime, IDisposable
{
    private readonly TemporaryFolders _host = new(), _home = new();
    private readonly CancellationTokenSource _stop = new(TimeSpan.FromSeconds(80));
    private readonly SilentServer _server = new();
    private readonly List<Visitor> _asked = [];
    private readonly Profile _hostProfile = Profile.Create(Name("Lunar Raptor")), _friend = Profile.Create(Name("Silver Gecko")) with { Picture = ProfilePicture.All[5] };
    private readonly int _levelPort;
    private readonly TestLog _log;
    private HostAnswer _answer = HostAnswer.LetIn;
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

    private async Task<IOpenDoor> OpenAsync(Func<Visitor, CancellationToken, Task<HostAnswer>>? ask = null) => (await new FriendDoor(_host.Folders, _host.Get<ISaveStore>(), _host.Get<FriendService>(), new NoRouter(), TimeProvider.System, new TestLogger<FriendDoor>(_log)) { Networks = IPAddress.Loopback, UsualPort = 0 }.OpenAsync(_hostProfile, _server, ask ?? ((visitor, _) =>
    {
        _asked.Add(visitor);
        return Task.FromResult(_answer);
    }), _stop.Token)).Value!;

    private Task<Phylum.Launcher.Application.Common.Result<IVisit, JoinError>> VisitAsync(Invitation invitation) => VisitAsync(invitation, _friend, _home);

    private Task<Phylum.Launcher.Application.Common.Result<IVisit, JoinError>> VisitAsync(Invitation invitation, Profile who, TemporaryFolders home, CancellationToken? stop = null) =>
        new FriendVisit(home.Folders, home.Get<SavesLock>(), home.Get<LeftoverServers>(), home.Get<ISaveStore>(), home.Get<FriendService>(), new TestLogger<FriendVisit>(_log)) { LevelPort = _levelPort }
            .StartAsync(who, new JoinRequest { Invitation = invitation }, new Progress<JoinStage>(), stop ?? _stop.Token);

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
    public async Task One_code_is_enough_for_all_friends_and_the_host_is_asked_about_each()
    {
        var invitation = _door.Invite();
        using var elsewhere = new TemporaryFolders();

        await using (var visit = (await VisitAsync(invitation)).Value!)
        {
        }
        await using var other = (await VisitAsync(invitation, Profile.Create(Name("Amber Fox")), elsewhere)).Value!;

        Assert.Equal(["Silver Gecko", "Amber Fox"], _asked.Select(visitor => visitor.Name.Value));
    }

    [Fact]
    public async Task Whoever_was_refused_is_not_asked_about_again_until_there_is_a_new_code()
    {
        _answer = HostAnswer.Refuse;
        var invitation = _door.Invite();

        Assert.Equal(JoinError.HostSaidNo, (await VisitAsync(invitation)).Error);
        Assert.Equal(JoinError.HostSaidNo, (await VisitAsync(invitation)).Error);
        Assert.Single(_asked);
        Assert.False(File.Exists(AtHost));
        Assert.Empty(_door.Visitors);

        _answer = HostAnswer.LetIn;  // It was a mistake
        await using var visit = (await VisitAsync(_door.Invite())).Value!;
        Assert.Equal(2, _asked.Count);
    }

    [Fact]
    public async Task A_replaced_code_stops_working_but_not_for_those_who_were_in()
    {
        var old = _door.Invite();
        await using (var visit = (await VisitAsync(old)).Value!)
        {
        }
        _door.Invite();
        using var elsewhere = new TemporaryFolders();

        Assert.Equal(JoinError.OldCode, (await VisitAsync(old, Profile.Create(Name("Amber Fox")), elsewhere)).Error);
        await using var again = (await VisitAsync(old)).Value!;
        Assert.Single(_asked);
    }

    [Fact]
    public async Task Whoever_was_sent_away_does_not_come_back_with_the_same_code()
    {
        var invitation = _door.Invite();
        await using (var visit = (await VisitAsync(invitation)).Value!)
        {
            await _door.RemoveAsync(KeyFingerprint.Of(_friend.Key.PublicKey.Span));
        }

        Assert.Equal(JoinError.HostSaidNo, (await VisitAsync(invitation)).Error);
        Assert.Single(_asked);
    }

    [Fact]
    public async Task Giving_up_is_no_refusal_and_a_leaked_code_brings_three_questions_at_once_at_most()
    {
        var answer = new TaskCompletionSource<HostAnswer>();
        await _door.DisposeAsync();
        _door = await OpenAsync(async (visitor, cancellation) =>
        {
            lock (_asked)
            {
                _asked.Add(visitor);
            }
            return await answer.Task.WaitAsync(cancellation);
        });
        var invitation = _door.Invite();
        var secret = invitation.Secret.ToArray();
        var waiting = new List<(Quic.QuicLink Link, Wire Wire)>();
        for (var i = 0; i < 4; ++i)
        {
            var (link, stream) = await KnockAsync();
            var wire = new Wire(stream);
            await wire.SendAsync(new Hello(Wire.Version, "Stranger", null, secret, null, null), _stop.Token);
            waiting.Add((link, wire));
            if (i < 3)
            {
                await WaitUntilAsync(() => _asked.Count == i + 1);
            }
        }

        Assert.Equal(AnswerKind.Full, (await waiting[3].Wire.ReceiveAnswerAsync(_stop.Token)).Kind);
        Assert.Equal(3, _asked.Count);
        foreach (var (link, wire) in waiting)
        {
            wire.Dispose();
            await link.DisposeAsync();
        }

        // Our friend gives up as well, and tries again
        using (var impatient = new CancellationTokenSource())
        {
            var first = VisitAsync(invitation, _friend, _home, impatient.Token);
            await WaitUntilAsync(() => _asked.Count == 4);
            await impatient.CancelAsync();
            await Assert.ThrowsAnyAsync<OperationCanceledException>(() => first);
        }
        var second = VisitAsync(invitation);
        await WaitUntilAsync(() => _asked.Count == 5);
        answer.SetResult(HostAnswer.LetIn);
        await using var visit = (await second).Value!;
    }

    [Fact]
    public async Task The_host_sees_who_was_here_before()
    {
        await using (var visit = (await VisitAsync(_door.Invite())).Value!)
        {
        }
        await _door.DisposeAsync();
        _door = await OpenAsync();

        await using var again = (await VisitAsync(_door.Invite())).Value!;

        Assert.Equal([VisitorPast.None, VisitorPast.WasHere], _asked.Select(visitor => visitor.Past));
    }

    [Fact]
    public async Task The_host_sees_when_a_name_comes_with_another_key()
    {
        HaveProgress();
        await using (var visit = (await VisitAsync(_door.Invite())).Value!)
        {
        }
        using var elsewhere = new TemporaryFolders();

        await using var other = (await VisitAsync(_door.Invite(), Profile.Create(Name("silver gecko")), elsewhere)).Value!;

        Assert.Equal(VisitorPast.OnlyTheName, _asked[1].Past);
    }

    [Fact]
    public async Task After_three_refusals_in_a_row_the_code_ends()
    {
        _answer = HostAnswer.Refuse;
        var invitation = _door.Invite();
        var changes = 0;
        _door.Changed += () => ++changes;
        using var elsewhere = new TemporaryFolders();
        Task<Phylum.Launcher.Application.Common.Result<IVisit, JoinError>> StrangerAsync() => VisitAsync(invitation, Profile.Create(Name("Stranger")), elsewhere);

        await StrangerAsync();
        await StrangerAsync();
        Assert.True(_door.HasCode);
        _answer = HostAnswer.LetIn;
        await using (var visit = (await VisitAsync(invitation)).Value!)
        {
        }
        _answer = HostAnswer.Refuse;
        await StrangerAsync();
        await StrangerAsync();
        Assert.True(_door.HasCode);  // They were not in a row
        changes = 0;
        await StrangerAsync();

        Assert.False(_door.HasCode);
        Assert.Equal(1, changes);
        Assert.Equal(JoinError.OldCode, (await StrangerAsync()).Error);
        _door.Invite();
        Assert.True(_door.HasCode);
    }

    [Fact]
    public async Task Strangers_with_questions_do_not_keep_an_old_friend_out()
    {
        await using (var visit = (await VisitAsync(_door.Invite())).Value!)
        {
        }
        await _door.DisposeAsync();
        var never = new TaskCompletionSource<HostAnswer>();
        _door = await OpenAsync(async (visitor, cancellation) =>
        {
            lock (_asked)
            {
                _asked.Add(visitor);
            }
            return visitor.Past == VisitorPast.WasHere ? HostAnswer.LetIn : await never.Task.WaitAsync(cancellation);
        });
        var invitation = _door.Invite();
        var strangers = new List<Quic.QuicLink>();
        for (var i = 0; i < 3; ++i)
        {
            var (link, stream) = await KnockAsync();
            using var wire = new Wire(stream);
            await wire.SendAsync(new Hello(Wire.Version, "Stranger", null, invitation.Secret.ToArray(), null, null), _stop.Token);
            strangers.Add(link);
            await WaitUntilAsync(() => _asked.Count == i + 2);
        }

        await using var friend = (await VisitAsync(invitation)).Value!;

        foreach (var link in strangers)
        {
            await link.DisposeAsync();
        }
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

    [Theory]
    [InlineData(Wire.Version - 1, "Silver Gecko", nameof(AnswerKind.OtherVersion))]
    [InlineData(Wire.Version + 1, "Silver Gecko", nameof(AnswerKind.OtherVersion))]
    [InlineData(Wire.Version, "<no name>", nameof(AnswerKind.No))]
    [InlineData(Wire.Version, "Silver Gecko", nameof(AnswerKind.OldCode))]
    public async Task Who_is_refused_learns_why_even_if_they_read_it_late(int version, string name, string reason)
    {
        var (link, stream) = await KnockAsync();
        await using var end = link;
        await using var endOfStream = stream;
        using var wire = new Wire(stream);
        await wire.SendAsync(new Hello(version, name, null, new byte[10], new byte[32], null), _stop.Token);

        await Task.Delay(700);

        Assert.False(link.Closed.IsCompleted);  // Closing throws away what is still on its way
        Assert.Equal(reason, $"{(await wire.ReceiveAnswerAsync(_stop.Token)).Kind}");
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
        await _door.DisposeAsync().AsTask().WaitAsync(TimeSpan.FromSeconds(5));

        Assert.Empty(_door.Visitors);
    }

    /// <summary>A stranger's launcher that says what it likes.</summary>
    private async Task<(Quic.QuicLink Link, Quic.QuicByteStream Stream)> KnockAsync(ProfileKey? key = null)
    {
        var link = await CallAsync(key ?? ProfileKey.New());
        return (link, await link.OpenStreamAsync(_stop.Token));
    }

    private async Task<Quic.QuicLink> CallAsync(ProfileKey key)
    {
        var host = System.Security.Cryptography.SHA256.HashData(_hostProfile.Key.PublicKey.Span);
        return (await Quic.QuicLink.ConnectAsync(new Quic.PeerIdentity(key.ToArray()), new IPEndPoint(IPAddress.Loopback, _door.Port), host, _stop.Token))!;
    }

    [Fact]
    public async Task The_host_waits_until_the_last_progress_has_arrived_not_an_earlier_one()
    {
        HaveProgress();
        var (link, stream) = await KnockAsync(_friend.Key);
        await using var end = link;
        await using var endOfStream = stream;
        using var wire = new Wire(stream);
        await wire.SendAsync(new Hello(Wire.Version, "Silver Gecko", null, _door.Invite().Secret.ToArray(), new byte[32], null), _stop.Token);
        Assert.Equal(AnswerKind.Welcome, (await wire.ReceiveAnswerAsync(_stop.Token)).Kind);
        await wire.SendAsync(MessageKind.Save, await File.ReadAllBytesAsync(AtHome), _stop.Token);
        await wire.ReceiveAsync(MessageKind.Kept, _stop.Token);
        await WaitUntilAsync(() => _door.Visitors.Count == 1 && File.Exists(AtHost));
        WinLevels(20);
        await wire.SendAsync(MessageKind.Leaving, ReadOnlyMemory<byte>.Empty, _stop.Token);
        var last = await wire.ReceiveAsync(MessageKind.Save, _stop.Token);

        await wire.SendAsync(MessageKind.Kept, KnownSaves.HashOf([1]), _stop.Token);  // The answer to an earlier one, late
        var goodbye = wire.ReceiveAsync(MessageKind.Bye, _stop.Token);
        Assert.NotSame(goodbye, await Task.WhenAny(goodbye, Task.Delay(1500)));

        await wire.SendAsync(MessageKind.Kept, KnownSaves.HashOf(last), _stop.Token);
        await goodbye.WaitAsync(TimeSpan.FromSeconds(5));
    }

    [Fact]
    public async Task Who_leaves_after_the_host_has_closed_hears_that_all_is_well()
    {
        HaveProgress();
        await using var visit = (await VisitAsync(_door.Invite())).Value!;
        await WaitUntilAsync(() => File.Exists(AtHost));
        WinLevels(15);
        await _door.DisposeAsync();

        Assert.True(await visit.LeaveAsync());
    }

    [Fact]
    public async Task A_host_that_stops_reading_does_not_hold_the_guest_for_ever()
    {
        HaveProgress();
        var save = XElement.Load(AtHome);
        save.Add(new XElement("filler", new string('x', 2_000_000)));  // More than fits on the line before the other side reads
        save.Save(AtHome);
        var key = ProfileKey.New();
        var identity = new Quic.PeerIdentity(key.ToArray());
        await using var listener = Quic.QuicLinkListener.Open(identity, new IPEndPoint(IPAddress.Loopback, 0));
        var code = Invitation.Create([new IPEndPoint(IPAddress.Loopback, listener.Port)], KeyFingerprint.Of(key.PublicKey.Span), DateTimeOffset.UtcNow.AddHours(1));
        var visiting = new FriendVisit(_home.Folders, _home.Get<SavesLock>(), _home.Get<LeftoverServers>(), _home.Get<ISaveStore>(), _home.Get<FriendService>(), new TestLogger<FriendVisit>(_log)) { LevelPort = _levelPort, SendTime = TimeSpan.FromSeconds(1) }
            .StartAsync(_friend, new JoinRequest { Invitation = code }, new Progress<JoinStage>(), _stop.Token);

        await using var link = await listener.AcceptAsync(_stop.Token);
        await using var stream = await link.AcceptStreamAsync(_stop.Token);
        using var wire = new Wire(stream);
        await wire.ReceiveHelloAsync(_stop.Token);
        await wire.SendAsync(new Answer(AnswerKind.Welcome, _friend.Save.Value, 40001, 40002, 40003, [40002], NeedsSave: true), _stop.Token);

        Assert.Equal(JoinError.ConnectionLost, (await visiting.WaitAsync(TimeSpan.FromSeconds(10))).Error);
    }

    [Fact]
    public async Task A_guest_cannot_call_as_often_as_they_like()
    {
        var key = ProfileKey.New();
        Assert.NotNull(await AddressOfAsync(key));  // Invited, let in and gone again

        var calls = new List<Quic.QuicLink>();
        for (var i = 0; i < 10; ++i)
        {
            calls.Add(await CallAsync(key));
        }
        await WaitUntilAsync(() => calls.Count(call => call.Closed.IsCompleted) == 7);
        await Task.Delay(300);

        Assert.Equal(3, calls.Count(call => !call.Closed.IsCompleted));
        foreach (var call in calls)
        {
            await call.DisposeAsync();
        }
    }

    [Fact]
    public async Task A_new_backup_stays_even_if_the_clock_was_ahead_before()
    {
        var folder = Path.Combine(_home.Folders.Data, "before-visit");
        Directory.CreateDirectory(folder);
        for (var i = 10; i < 20; ++i)
        {
            await File.WriteAllTextAsync(Path.Combine(folder, $"{_friend.Save.Value}-209901{i}-120000-000.xml"), $"<user><name>{i}</name><account/></user>");
        }

        await Backups.KeepAsync(_home.Folders, BackupReason.BeforeVisit, _friend.Save, "<user><name>now</name><account/></user>"u8.ToArray(), _stop.Token);

        var kept = Directory.GetFiles(folder).Select(File.ReadAllText).ToList();
        Assert.Equal(10, kept.Count);
        Assert.Contains(kept, text => text.Contains("now", StringComparison.Ordinal));
    }

    [Fact]
    public async Task An_address_stays_with_its_guest_even_after_they_are_gone()
    {
        var ana = ProfileKey.New();
        var before = await AddressOfAsync(ana);

        // In a level her place is kept for a while, and she is known there by her address
        var other = await AddressOfAsync(ProfileKey.New());

        Assert.NotEqual(before, other);
        Assert.Equal(before, await AddressOfAsync(ana));
    }

    /// <summary>Comes, opens a connection to the server as a game does, and is gone again.</summary>
    private async Task<IPAddress> AddressOfAsync(ProfileKey key)
    {
        var (link, stream) = await KnockAsync(key);
        using var wire = new Wire(stream);
        await wire.SendAsync(new Hello(Wire.Version, "Many Guests", null, _door.Invite().Secret.ToArray(), new byte[32], null), _stop.Token);
        Assert.Equal(AnswerKind.Welcome, (await wire.ReceiveAnswerAsync(_stop.Token)).Kind);
        await wire.SendAsync(MessageKind.Save, ReadOnlyMemory<byte>.Empty, _stop.Token);
        await wire.ReceiveAsync(MessageKind.Kept, _stop.Token);
        await WaitUntilAsync(() => _door.Visitors.Count == 1);
        var game = await link.OpenStreamAsync(_stop.Token);
        await game.WriteAsync(new[] { (byte)(_server.Ports.Web >> 8), (byte)_server.Ports.Web }, _stop.Token);
        var address = await _server.NextCallerAsync(_stop.Token);
        link.Close();
        await game.DisposeAsync();
        await stream.DisposeAsync();
        await link.DisposeAsync();
        await WaitUntilAsync(() => _door.Visitors.Count == 0);
        return address;
    }

    [Fact]
    public async Task The_looks_of_changed_heroes_travel_there_and_back()
    {
        HaveProgress();
        var before = Look(4, content: 1);
        ChangeHero(AtHome, _home, before, number: 3);  // As older versions counted them

        await using (var visit = (await VisitAsync(_door.Invite())).Value!)
        {
            await WaitUntilAsync(() => File.Exists(AtHost));
            Assert.Equal(before.Large.ToArray(), PictureAt(_host, before));
            Assert.Equal($"{before.Number}", VersionAt(AtHost));

            // Edited on the host's server, and one that nobody has the pictures of
            var after = Look(4, content: 2);
            ChangeHero(AtHost, _host, after, after.Number);
            WinLevels(9);
            Assert.True(await visit.LeaveAsync());
            Assert.Equal(after.Large.ToArray(), PictureAt(_home, after));
            Assert.Equal($"{after.Number}", VersionAt(AtHome));
        }
    }

    [Fact]
    public async Task A_hero_whose_pictures_are_missing_keeps_its_number()
    {
        HaveProgress();
        ChangeHero(AtHome, null, Look(4, content: 1), number: 77);

        await using var visit = (await VisitAsync(_door.Invite())).Value!;
        await WaitUntilAsync(() => File.Exists(AtHost));
        Assert.Equal("77", VersionAt(AtHost));
        WinLevels(9);
        Assert.True(await visit.LeaveAsync());

        Assert.Equal("77", VersionAt(AtHome));
    }

    [Fact]
    public async Task Only_looks_that_were_asked_for_are_taken()
    {
        var (link, stream) = await KnockAsync();
        await using var end = link;
        await using var endOfStream = stream;
        using var wire = new Wire(stream);
        await wire.SendAsync(new Hello(Wire.Version, "Painter", null, _door.Invite().Secret.ToArray(), new byte[32], null), _stop.Token);
        Assert.Equal(AnswerKind.Welcome, (await wire.ReceiveAnswerAsync(_stop.Token)).Kind);
        var look = Look(4, content: 1);

        await wire.SendAsync(look, _stop.Token);

        await Assert.ThrowsAnyAsync<IOException>(async () => await wire.ReceiveAsync(_stop.Token));
        Assert.False(Directory.Exists(_host.Folders.HeroPictures));
    }

    private static HeroLook Look(uint hero, byte content)
    {
        Assert.True(HeroLook.TryCreate(hero, Png(HeroLook.LargeSide), Png(HeroLook.ThumbSide), out var look));
        return look;

        // Begins and ends as one of that size does
        byte[] Png(int side) =>
        [
            0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0, 0, 0, 13, 0x49, 0x48, 0x44, 0x52, 0, 0, (byte)(side >> 8), (byte)side, 0, 0, (byte)(side >> 8), (byte)side,
            content, 0, 0, 0, 0, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82,
        ];
    }

    private static void ChangeHero(string path, TemporaryFolders? pictures, HeroLook look, uint number)
    {
        var save = XElement.Load(path);
        save.Element("creatures")?.Remove();
        save.Add(new XElement("creatures", new XElement("creature", new XElement("id", look.Hero), new XElement("version", number))));
        save.Save(path);
        if (pictures is not null)
        {
            Directory.CreateDirectory(pictures.Folders.HeroPictures);
            File.WriteAllBytes(Path.Combine(pictures.Folders.HeroPictures, $"{look.Hero}_{number}_large.png"), look.Large.ToArray());
            File.WriteAllBytes(Path.Combine(pictures.Folders.HeroPictures, $"{look.Hero}_{number}_thumb.png"), look.Thumb.ToArray());
        }
    }

    private static byte[] PictureAt(TemporaryFolders folders, HeroLook look) => File.ReadAllBytes(Path.Combine(folders.Folders.HeroPictures, $"{look.Hero}_{look.Number}_large.png"));

    private static string VersionAt(string path) => XElement.Load(path).Element("creatures")!.Element("creature")!.Element("version")!.Value;

    [Fact]
    public void A_save_that_is_nested_deeply_is_none()
    {
        var deep = $"<user><name>x</name><account>{string.Concat(Enumerable.Repeat("<a>", 8000))}{string.Concat(Enumerable.Repeat("</a>", 8000))}</account></user>";

        Assert.Null(FriendSave.ForHost(System.Text.Encoding.UTF8.GetBytes(deep), null, Name("Silver Gecko")));
    }

    [Fact]
    public async Task Whom_the_friend_knows_is_not_the_hosts_business()
    {
        HaveProgress();
        await using var visit = (await VisitAsync(_door.Invite())).Value!;
        await WaitUntilAsync(() => File.Exists(AtHost));

        Assert.DoesNotContain("old friend", await File.ReadAllTextAsync(AtHost, _stop.Token), StringComparison.Ordinal);
    }

    [Fact]
    public async Task A_stranger_cannot_send_more_than_a_hello()
    {
        var (link, stream) = await KnockAsync();
        await using var end = link;
        await using var endOfStream = stream;
        await stream.WriteAsync(new byte[] { (byte)MessageKind.Save, 0, 0x7F, 0xFF, 0xFF }, _stop.Token);  // "8 MB of progress follow"

        await link.Closed.WaitAsync(TimeSpan.FromSeconds(5));  // Not after the ten seconds that a hello may take
    }

    [Fact]
    public async Task One_stranger_cannot_keep_the_friends_out()
    {
        var invitation = _door.Invite();
        await using (var visit = (await VisitAsync(invitation)).Value!)
        {
            Assert.True(await visit.LeaveAsync());
        }
        await WaitUntilAsync(() => _door.Visitors.Count == 0);
        var strangers = new List<Quic.QuicLink>();
        for (var i = 0; i < 24; ++i)
        {
            strangers.Add(await CallAsync(ProfileKey.New()));
        }
        await Task.Delay(500);
        var open = strangers.Count(stranger => !stranger.Closed.IsCompleted);
        await using (var again = (await VisitAsync(invitation)).Value!)  // From the same address, but the host knows them
        {
            Assert.True(await again.LeaveAsync());
        }
        foreach (var stranger in strangers)
        {
            await stranger.DisposeAsync();
        }

        Assert.InRange(open, 1, 6);
    }

    [Fact]
    public async Task An_address_that_makes_no_sense_does_not_spoil_the_others()
    {
        HaveProgress();
        var right = _door.Invite();
        foreach (var odd in (string[])["0.0.0.0", "255.255.255.255", "224.0.0.1", "::", "ff02::1", "fe80::1"])
        {
            var invitation = WithPlaces(right, [new IPEndPoint(IPAddress.Parse(odd), 1), .. right.Places]);
            var start = await VisitAsync(invitation);
            Assert.True(start.IsSuccess, $"{odd}: {start.Error}");
            await using var visit = start.Value!;
        }
    }

    /// <summary>What a host does who means no good, or has a fault.</summary>
    private void LoseHeroes()
    {
        var save = XElement.Load(AtHost);
        save.Element("account")!.Element("chain_progression")!.Value = "1";
        save.Save(AtHost);
    }

    [Fact]
    public async Task What_a_visit_took_away_can_be_brought_back_and_stays()
    {
        HaveProgress();
        var restore = new RestoreService(_home.Get<ISaveBackups>());
        var began = TimeProvider.System.GetUtcNow();
        Assert.Empty(await restore.ListAsync(_friend));
        var invitation = _door.Invite();
        await using (var visit = (await VisitAsync(invitation)).Value!)
        {
            await WaitUntilAsync(() => File.Exists(AtHost));
            LoseHeroes();
            Assert.True(await visit.LeaveAsync());
            Assert.Equal(RestoreError.AlreadyPlaying, await restore.RestoreAsync(_friend, (await restore.ListAsync(_friend))[0]));
        }
        await WaitUntilAsync(() => _door.Visitors.Count == 0);

        var loss = await restore.FindLossAsync(_friend, began);
        Assert.NotNull(loss);
        Assert.Equal((7, 1), (loss.Before.Contents.Progress.LevelsDone, loss.Now.Progress.LevelsDone));
        Assert.Null(await restore.FindLossAsync(_friend, TimeProvider.System.GetUtcNow()));  // A later visit that brought nothing
        Assert.Null(await restore.RestoreAsync(_friend, loss.Before));
        Assert.Equal("7", LevelsAtHome());
        Assert.Equal([BackupReason.BeforeRestore, BackupReason.BeforeVisit], (await restore.ListAsync(_friend)).Select(backup => backup.Reason));

        // The host knows this version from before and has made its own out of it. Ours counts all the same
        await using (var again = (await VisitAsync(invitation)).Value!)
        {
            await WaitUntilAsync(() => XElement.Load(AtHost).Element("account")!.Element("chain_progression")!.Value == "7");
            WinLevels(8);
            Assert.True(await again.LeaveAsync());
        }
        Assert.Equal("8", LevelsAtHome());
        await WaitUntilAsync(() => _door.Visitors.Count == 0);
        WinLevels(9);  // Told once is enough: from here on the host's newer copy counts again
        await using var third = (await VisitAsync(invitation)).Value!;
        Assert.True(await third.LeaveAsync());
        Assert.Equal("9", LevelsAtHome());
    }

    [Fact]
    public async Task A_visit_that_took_nothing_is_no_loss()
    {
        HaveProgress();
        var began = TimeProvider.System.GetUtcNow();
        await using (var visit = (await VisitAsync(_door.Invite())).Value!)
        {
            await WaitUntilAsync(() => File.Exists(AtHost));
            WinLevels(8);
            Assert.True(await visit.LeaveAsync());
        }

        Assert.Null(await new RestoreService(_home.Get<ISaveBackups>()).FindLossAsync(_friend, began));
    }

    [Fact]
    public async Task A_damaged_save_can_be_replaced_by_a_backup()
    {
        HaveProgress();
        var restore = new RestoreService(_home.Get<ISaveBackups>());
        await using (var visit = (await VisitAsync(_door.Invite())).Value!)
        {
            await WaitUntilAsync(() => File.Exists(AtHost));
            WinLevels(8);
            Assert.True(await visit.LeaveAsync());
        }
        await File.WriteAllTextAsync(AtHome, "<us", _stop.Token);

        Assert.Null(await restore.RestoreAsync(_friend, Assert.Single(await restore.ListAsync(_friend))));
        Assert.Equal("7", LevelsAtHome());
        Assert.Equal(RestoreError.NotThere, await restore.RestoreAsync(_friend, new SaveBackup("../../x.xml", default, BackupReason.BeforeVisit, null!)));
    }

    [Fact]
    public async Task What_was_brought_back_stays_even_if_the_host_could_not_take_it_at_first()
    {
        HaveProgress();
        var restore = new RestoreService(_home.Get<ISaveBackups>());
        var invitation = _door.Invite();
        await using (var visit = (await VisitAsync(invitation)).Value!)
        {
            await WaitUntilAsync(() => File.Exists(AtHost));
            LoseHeroes();
            Assert.True(await visit.LeaveAsync());
        }
        await WaitUntilAsync(() => _door.Visitors.Count == 0);
        Assert.Null(await restore.RestoreAsync(_friend, (await restore.ListAsync(_friend))[0]));

        _server.LetsGo = false;
        await using (var broken = (await VisitAsync(invitation)).Value!)
        {
            Assert.False(await broken.LeaveAsync());
        }
        await WaitUntilAsync(() => _door.Visitors.Count == 0);
        _server.LetsGo = true;
        await using (var again = (await VisitAsync(invitation)).Value!)
        {
            await WaitUntilAsync(() => _door.Visitors.Count == 1);
            Assert.True(await again.LeaveAsync());
        }

        Assert.Equal("7", LevelsAtHome());
    }

    [Fact]
    public async Task Nobody_hears_that_all_is_well_when_the_server_could_not_save()
    {
        HaveProgress();
        await using var visit = (await VisitAsync(_door.Invite())).Value!;
        await WaitUntilAsync(() => _door.Visitors.Count == 1 && File.Exists(AtHost));
        _server.LetsGo = false;

        Assert.False(await visit.LeaveAsync());
    }

    [Fact]
    public async Task Visits_that_changed_nothing_do_not_push_out_the_copies_that_matter()
    {
        HaveProgress();
        var invitation = _door.Invite();
        for (var i = 0; i < 3; ++i)
        {
            await using var visit = (await VisitAsync(invitation)).Value!;
            Assert.True(await visit.LeaveAsync());
        }

        // The first came home in the host's way of writing, so there may be one more than the state itself
        Assert.InRange((await _home.Get<ISaveBackups>().ListAsync(_friend.Save, _stop.Token)).Count, 1, 2);
    }

    [Fact]
    public async Task A_damaged_copy_at_the_hosts_does_not_lock_the_friend_out()
    {
        HaveProgress();
        var invitation = _door.Invite();
        await using (var visit = (await VisitAsync(invitation)).Value!)
        {
            Assert.True(await visit.LeaveAsync());
        }
        await WaitUntilAsync(() => _door.Visitors.Count == 0);
        await File.WriteAllTextAsync(AtHost, "<us", _stop.Token);

        await using var again = (await VisitAsync(invitation)).Value!;
        await WaitUntilAsync(() => new FileInfo(AtHost).Length > 3);
        Assert.Equal("7", XElement.Load(AtHost).Element("account")!.Element("chain_progression")!.Value);
    }

    [Fact]
    public async Task Two_friends_of_one_name_never_have_the_same_one_here()
    {
        using var otherHome = new TemporaryFolders();
        var other = Profile.Create(_friend.Name);
        var invitation = _door.Invite();
        await using (var visit = (await VisitAsync(invitation)).Value!)
        {
            await WaitUntilAsync(() => _door.Visitors.Count == 1);
            Assert.Equal("Silver Gecko", _door.Visitors[0].Name.Value);
            // Their line breaks. The server still has them under this name
        }
        await WaitUntilAsync(() => _door.Visitors.Count == 0);
        var start = await new FriendVisit(otherHome.Folders, otherHome.Get<SavesLock>(), otherHome.Get<LeftoverServers>(), otherHome.Get<ISaveStore>(), otherHome.Get<FriendService>(), new TestLogger<FriendVisit>(_log)) { LevelPort = _levelPort }
            .StartAsync(other, new JoinRequest { Invitation = _door.Invite() }, new Progress<JoinStage>(), _stop.Token);
        await using (var visit = start.Value!)
        {
            await WaitUntilAsync(() => _door.Visitors.Count == 1);
            Assert.Equal("Silver Gecko-2", _door.Visitors[0].Name.Value);
        }
        await WaitUntilAsync(() => _door.Visitors.Count == 0);

        await using var again = (await VisitAsync(invitation)).Value!;
        await WaitUntilAsync(() => _door.Visitors.Count == 1);
        Assert.Equal("Silver Gecko", _door.Visitors[0].Name.Value);
    }

    [Theory]
    [InlineData("<user><name>x</name><account xmlns=\"q\"><id>5</id></account><account><id>1</id></account></user>")]
    [InlineData("<user><name>x</name><password xmlns=\"q\">known</password><password/><account><id>1</id></account></user>")]
    [InlineData("<user><name>x</name><q:account xmlns:q=\"q\"/><account><id>1</id></account></user>")]
    public void A_save_that_the_server_would_read_in_another_way_is_none(string text) =>
        Assert.Null(FriendSave.ForHost(System.Text.Encoding.UTF8.GetBytes(text), null, Name("Silver Gecko")));

    private string LevelsAtHome() => XElement.Load(AtHome).Element("account")!.Element("chain_progression")!.Value;

    private static Invitation WithPlaces(Invitation right, IReadOnlyList<IPEndPoint> places) =>
        (Invitation)Activator.CreateInstance(typeof(Invitation), System.Reflection.BindingFlags.Instance | System.Reflection.BindingFlags.NonPublic, null, [places, right.Host, right.Secret.ToArray(), right.Expires], null)!;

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

        public async Task<IPAddress> NextCallerAsync(CancellationToken cancellation)
        {
            using var caller = await _listener.AcceptTcpClientAsync(cancellation);
            return ((IPEndPoint)caller.Client.RemoteEndPoint!).Address;
        }

        public ServerPorts Ports => new(((IPEndPoint)_listener.LocalEndpoint).Port, ((IPEndPoint)_listener.LocalEndpoint).Port) { Connections = [((IPEndPoint)_listener.LocalEndpoint).Port], Quality = 9 };

        public Task Ended { get; } = new TaskCompletionSource().Task;

        public Task AdmitAsync(Player player, SignInTicket ticket)
        {
            Admitted.Add((player, ticket));
            return Task.CompletedTask;
        }

        public ConcurrentBag<SaveKey> Released { get; } = [];

        /// <summary>False: it does not answer, or cannot save.</summary>
        public bool LetsGo { get; set; } = true;

        /// <summary>What the server still had in memory and writes when it lets go.</summary>
        public Action? WhenReleased { get; set; }

        public Task<bool> ReleaseAsync(SaveKey save, CancellationToken cancellation)
        {
            Released.Add(save);
            WhenReleased?.Invoke();
            return Task.FromResult(LetsGo);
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
