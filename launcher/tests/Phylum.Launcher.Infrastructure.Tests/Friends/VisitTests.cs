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
using Phylum.Launcher.Domain.Servers;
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
    private readonly TestLog _log;
    private HostAnswer _answer = HostAnswer.LetIn;
    private ServerSize _size = ServerSize.Home;
    private IOpenDoor _door = null!;
    private readonly RunningFleets _fleets;

    public VisitTests(Xunit.Abstractions.ITestOutputHelper output)
    {
        _log = new TestLog(output);
        _fleets = RunningFleets.Of(_server);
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

    private Task<IOpenDoor> OpenAsync(Func<Visitor, CancellationToken, Task<HostAnswer>>? ask = null) => OpenAsync(new InvitedFriends(_hostProfile, ask ?? ((visitor, _) =>
    {
        _asked.Add(visitor);
        return Task.FromResult(_answer);
    }), _host.Get<FriendService>(), _host.Get<IPastVisitors>(), TimeProvider.System));

    private Task<Phylum.Launcher.Application.Common.Result<IVisit, JoinError>> VisitAsync(Invitation invitation) => VisitAsync(invitation, _friend, _home);

    private Task<Phylum.Launcher.Application.Common.Result<IVisit, JoinError>> VisitAsync(Invitation invitation, Profile who, TemporaryFolders home, CancellationToken? stop = null) =>
        new FriendVisit(home.Folders, home.Get<SavesLock>(), home.Get<LeftoverServers>(), home.Get<ISaveStore>(), home.Get<FriendService>(), new TestLogger<FriendVisit>(_log))
            .StartAsync(who, new JoinRequest { Invitation = invitation, ShowsNewItems = true }, new Progress<JoinStage>(), stop ?? _stop.Token);

    private string AtHome => _home.SavePath(_friend.Save.Value);

    private string AtHost => _host.SavePath(SaveKey.ForFriend(KeyFingerprint.Of(_friend.Key.PublicKey.Span)).Value);

    private void HaveProgress(string id = "77")
    {
        _home.AddServerSave(_friend.Save.Value, "Silver Gecko");
        var save = LoadSave(AtHome);
        save.Element("account")!.Add(new XElement("id", id));
        save.Add(new XElement("contacts", new XElement("friends", "old friend")));
        save.Save(AtHome);
    }

    /// <summary>What the host's server does when the friend wins levels there.</summary>
    private void WinLevels(int levels)
    {
        var save = LoadSave(AtHost);
        save.Element("account")!.Element("chain_progression")!.Value = $"{levels}";
        save.Element("contacts")?.SetValue("somebody at the host's");
        save.Save(AtHost);
    }

    [Fact]
    public async Task Heroes_go_there_and_come_back_with_what_they_won()
    {
        HaveProgress();
        var start = await VisitAsync((await _door.InviteAsync()));
        Assert.Null(start.Error);
        await using var visit = start.Value!;

        var asked = Assert.Single(_asked);
        Assert.Equal((Name("Silver Gecko"), _friend.Picture), (asked.Name, asked.Picture));
        Assert.Equal(KeyFingerprint.Of(_friend.Key.PublicKey.Span), asked.Key);
        await WaitUntilAsync(() => _door.Visitors.Count == 1 && File.Exists(AtHost));
        var there = LoadSave(AtHost);
        Assert.Equal("", there.Element("password")!.Value);
        Assert.NotEqual("77", there.Element("account")!.Element("id")!.Value);

        var ticket = await visit.NewTicketAsync();
        var (player, admitted) = Assert.Single(_server.Admitted);
        Assert.Equal(ticket.Value, admitted.Value);
        Assert.Equal((visit.Account, _friend.Name, true), (player.Save, player.Name, player.ShowsNewItems));

        WinLevels(12);
        Assert.True(await visit.LeaveAsync());

        var here = LoadSave(AtHome);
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
        await using var visit = (await VisitAsync((await _door.InviteAsync()))).Value!;
        await WaitUntilAsync(() => File.Exists(AtHost));

        Assert.Empty(await _host.Get<ProfileService>().AdoptSavesAsync());
    }

    [Fact]
    public async Task One_code_is_enough_for_all_friends_and_the_host_is_asked_about_each()
    {
        var invitation = (await _door.InviteAsync());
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
        var invitation = (await _door.InviteAsync());

        Assert.Equal(JoinError.HostSaidNo, (await VisitAsync(invitation)).Error);
        Assert.Equal(JoinError.HostSaidNo, (await VisitAsync(invitation)).Error);
        Assert.Single(_asked);
        Assert.False(File.Exists(AtHost));
        Assert.Empty(_door.Visitors);

        _answer = HostAnswer.LetIn;  // It was a mistake
        await using var visit = (await VisitAsync((await _door.InviteAsync()))).Value!;
        Assert.Equal(2, _asked.Count);
    }

    [Fact]
    public async Task A_replaced_code_stops_working_but_not_for_those_who_were_in()
    {
        var old = (await _door.InviteAsync());
        await using (var visit = (await VisitAsync(old)).Value!)
        {
        }
        await _door.InviteAsync();
        using var elsewhere = new TemporaryFolders();

        Assert.Equal(JoinError.OldCode, (await VisitAsync(old, Profile.Create(Name("Amber Fox")), elsewhere)).Error);
        await using var again = (await VisitAsync(old)).Value!;
        Assert.Single(_asked);
    }

    [Fact]
    public async Task Whoever_was_sent_away_does_not_come_back_with_the_same_code()
    {
        var invitation = (await _door.InviteAsync());
        await using (var visit = (await VisitAsync(invitation)).Value!)
        {
            await _door.RemoveAsync(KeyFingerprint.Of(_friend.Key.PublicKey.Span));
        }

        Assert.Equal(JoinError.HostSaidNo, (await VisitAsync(invitation)).Error);
        Assert.Single(_asked);
    }

    [Fact]
    public async Task Whoever_is_sent_away_can_read_why()
    {
        await using var visit = (await VisitAsync(await _door.InviteAsync())).Value!;

        await _door.RemoveAsync(KeyFingerprint.Of(_friend.Key.PublicKey.Span), "spam\n\u202Etxt");

        Assert.True(await visit.LeaveAsync());
        Assert.Equal("spamtxt", visit.LastWord);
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
        var invitation = (await _door.InviteAsync());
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
            var (first, _) = await KnockUntilAskedAsync(4, () => VisitAsync(invitation, _friend, _home, impatient.Token));
            await impatient.CancelAsync();
            await Assert.ThrowsAnyAsync<OperationCanceledException>(() => first);
        }
        var (second, _) = await KnockUntilAskedAsync(5, () => VisitAsync(invitation));
        answer.SetResult(HostAnswer.LetIn);
        await using var visit = (await second).Value!;
    }

    /// <summary>The door takes a moment to notice that those before have hung up. Until then there is no room for one more question.</summary>
    /// <returns>The visit that the host is asked about, and how often it took.</returns>
    private async Task<(Task<Phylum.Launcher.Application.Common.Result<IVisit, JoinError>> Visit, int Times)> KnockUntilAskedAsync(int asked, Func<Task<Phylum.Launcher.Application.Common.Result<IVisit, JoinError>>> visit)
    {
        for (var times = 1; ; ++times)
        {
            var going = visit();
            while (_asked.Count < asked && !going.IsCompleted)
            {
                await Task.Delay(20, _stop.Token);
            }
            if (_asked.Count >= asked)
            {
                return (going, times);
            }
            await going;
            await Task.Delay(50, _stop.Token);
        }
    }

    [Fact]
    public async Task The_host_sees_who_was_here_before()
    {
        await using (var visit = (await VisitAsync((await _door.InviteAsync()))).Value!)
        {
        }
        await _door.DisposeAsync();
        _door = await OpenAsync();

        await using var again = (await VisitAsync((await _door.InviteAsync()))).Value!;

        Assert.Equal([VisitorPast.None, VisitorPast.WasHere], _asked.Select(visitor => visitor.Past));
    }

    [Fact]
    public async Task The_host_sees_when_a_name_comes_with_another_key()
    {
        HaveProgress();
        await using (var visit = (await VisitAsync((await _door.InviteAsync()))).Value!)
        {
        }
        await WaitUntilAsync(() => _door.Visitors.Count == 0 && File.Exists(AtHost));  // Only their progress has the name
        using var elsewhere = new TemporaryFolders();

        await using var other = (await VisitAsync((await _door.InviteAsync()), Profile.Create(Name("silver gecko")), elsewhere)).Value!;

        Assert.Equal(VisitorPast.OnlyTheName, _asked[1].Past);
    }

    [Fact]
    public async Task After_three_refusals_in_a_row_the_code_ends()
    {
        _answer = HostAnswer.Refuse;
        var invitation = (await _door.InviteAsync());
        var changes = 0;
        var left = new TaskCompletionSource();
        _door.Changed += () =>
        {
            ++changes;
            if (_door.Visitors.Count == 0)
            {
                left.TrySetResult();
            }
        };
        using var elsewhere = new TemporaryFolders();
        Task<Phylum.Launcher.Application.Common.Result<IVisit, JoinError>> StrangerAsync() => VisitAsync(invitation, Profile.Create(Name("Stranger")), elsewhere);

        await StrangerAsync();
        await StrangerAsync();
        Assert.True(_door.HasCode);
        _answer = HostAnswer.LetIn;
        await using (var visit = (await VisitAsync(invitation)).Value!)
        {
        }
        await left.Task.WaitAsync(_stop.Token);  // The door notices a little later, and that is a change as well
        _answer = HostAnswer.Refuse;
        await StrangerAsync();
        await StrangerAsync();
        Assert.True(_door.HasCode);  // They were not in a row
        changes = 0;
        await StrangerAsync();

        Assert.False(_door.HasCode);
        Assert.Equal(1, changes);
        Assert.Equal(JoinError.OldCode, (await StrangerAsync()).Error);
        await _door.InviteAsync();
        Assert.True(_door.HasCode);
    }

    [Fact]
    public async Task Strangers_with_questions_do_not_keep_an_old_friend_out()
    {
        await using (var visit = (await VisitAsync((await _door.InviteAsync()))).Value!)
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
        var invitation = (await _door.InviteAsync());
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
        var invitation = (await _door.InviteAsync());
        await using (var visit = (await VisitAsync(invitation)).Value!)
        {
            await WaitUntilAsync(() => File.Exists(AtHost));
            WinLevels(9);
            // Disposed of without a goodbye, as when the line breaks
        }
        await WaitUntilAsync(() => _door.Visitors.Count == 0);
        Assert.Equal("7", LoadSave(AtHome).Element("account")!.Element("chain_progression")!.Value);

        await using var again = (await VisitAsync(invitation)).Value!;
        Assert.Single(_asked);  // Not asked a second time
        Assert.True(await again.LeaveAsync());

        Assert.Equal("9", LoadSave(AtHome).Element("account")!.Element("chain_progression")!.Value);
    }

    [Fact]
    public async Task What_they_won_elsewhere_meanwhile_counts()
    {
        HaveProgress();
        var invitation = (await _door.InviteAsync());
        await using (var visit = (await VisitAsync(invitation)).Value!)
        {
            Assert.True(await visit.LeaveAsync());
        }
        var save = LoadSave(AtHome);
        save.Element("account")!.Element("chain_progression")!.Value = "20";
        save.Save(AtHome);

        await using var again = (await VisitAsync(invitation)).Value!;
        await WaitUntilAsync(() => LoadSave(AtHost).Element("account")!.Element("chain_progression")!.Value == "20");
    }

    [Fact]
    public async Task When_the_host_closes_everybody_gets_their_progress_first()
    {
        HaveProgress();
        await using var visit = (await VisitAsync((await _door.InviteAsync()))).Value!;
        await WaitUntilAsync(() => File.Exists(AtHost));
        WinLevels(15);

        await _door.DisposeAsync();

        Assert.Equal("15", LoadSave(AtHome).Element("account")!.Element("chain_progression")!.Value);
    }

    [Fact]
    public async Task Who_plays_already_cannot_visit()
    {
        using var playing = _home.Get<SavesLock>().TryTake();

        Assert.Equal(JoinError.AlreadyPlaying, (await VisitAsync((await _door.InviteAsync()))).Error);
    }

    [Fact]
    public async Task What_the_server_had_not_saved_yet_comes_home_too()
    {
        HaveProgress();
        await using var visit = (await VisitAsync((await _door.InviteAsync()))).Value!;
        await WaitUntilAsync(() => File.Exists(AtHost));
        _server.WhenReleased = () => WinLevels(17);

        Assert.True(await visit.LeaveAsync());

        Assert.Equal("17", LoadSave(AtHome).Element("account")!.Element("chain_progression")!.Value);
    }

    [Fact]
    public async Task What_the_server_remembers_of_an_earlier_visit_does_not_win_over_newer_progress()
    {
        HaveProgress();
        var invitation = (await _door.InviteAsync());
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

        Assert.Equal("30", LoadSave(AtHome).Element("account")!.Element("chain_progression")!.Value);
    }

    [Fact]
    public async Task News_that_arrived_without_our_hearing_of_it_do_not_turn_the_clock_back()
    {
        HaveProgress();
        var invitation = (await _door.InviteAsync());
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

        Assert.Equal("11", LoadSave(AtHome).Element("account")!.Element("chain_progression")!.Value);
    }

    [Fact]
    public async Task A_lost_copy_at_the_hosts_does_not_empty_the_friends_progress()
    {
        HaveProgress();
        var invitation = (await _door.InviteAsync());
        await using (var visit = (await VisitAsync(invitation)).Value!)
        {
            Assert.True(await visit.LeaveAsync());
        }
        await WaitUntilAsync(() => _door.Visitors.Count == 0);
        File.Delete(AtHost);

        await using var again = (await VisitAsync(invitation)).Value!;
        await WaitUntilAsync(() => File.Exists(AtHost));

        Assert.Equal("7", LoadSave(AtHost).Element("account")!.Element("chain_progression")!.Value);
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
        await wire.SendAsync(new Hello(Wire.Version, "Quiet One", null, (await _door.InviteAsync()).Secret.ToArray(), new byte[32], null), _stop.Token);
        Assert.Equal(AnswerKind.Welcome, (await wire.ReceiveAnswerAsync(_stop.Token)).Kind);

        // The progress it should send never comes
        await _door.DisposeAsync().AsTask().WaitAsync(TimeSpan.FromSeconds(5));

        Assert.Empty(_door.Visitors);
    }

    /// <summary>A stranger's launcher that says what it likes.</summary>
    private async Task<(Quic.QuicLink Link, Quic.QuicByteStream Stream)> KnockAsync(ProfileKey? key = null, int? port = null)
    {
        var link = await CallAsync(key ?? ProfileKey.New(), port);
        return (link, await link.OpenStreamAsync(_stop.Token));
    }

    private async Task<Quic.QuicLink> CallAsync(ProfileKey key, int? port = null)
    {
        var host = System.Security.Cryptography.SHA256.HashData(_hostProfile.Key.PublicKey.Span);
        return (await Quic.QuicLink.ConnectAsync(new Quic.PeerIdentity(key.ToArray()), new IPEndPoint(IPAddress.Loopback, port ?? _door.Port), host, _stop.Token))!;
    }

    [Fact]
    public async Task The_host_waits_until_the_last_progress_has_arrived_not_an_earlier_one()
    {
        HaveProgress();
        var (link, stream) = await KnockAsync(_friend.Key);
        await using var end = link;
        await using var endOfStream = stream;
        using var wire = new Wire(stream);
        await wire.SendAsync(new Hello(Wire.Version, "Silver Gecko", null, (await _door.InviteAsync()).Secret.ToArray(), new byte[32], null), _stop.Token);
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
        await using var visit = (await VisitAsync((await _door.InviteAsync()))).Value!;
        await WaitUntilAsync(() => File.Exists(AtHost));
        WinLevels(15);
        await _door.DisposeAsync();

        Assert.True(await visit.LeaveAsync());
    }

    [Fact]
    public async Task Many_can_visit_a_large_server_each_with_an_address_of_their_own()
    {
        await _door.DisposeAsync();
        _size = new ServerSize(30);
        _door = await OpenAsync();
        using var level = new UdpClient(new IPEndPoint(IPAddress.Loopback, _server.Ports.Levels[0]));
        var guests = new List<(Quic.QuicLink Link, Quic.QuicByteStream Stream, Wire Wire)>();
        try
        {
            for (var i = 0; i < 30; ++i)
            {
                guests.Add(await EnterAsync(AnswerKind.Welcome));
            }
            await WaitUntilAsync(() => _door.Visitors.Count == 30);
            var places = new HashSet<IPAddress>();
            foreach (var guest in guests)
            {
                Assert.True(guest.Link.TrySend([1, 0], [7]));
                places.Add((await level.ReceiveAsync(_stop.Token)).RemoteEndPoint.Address);
            }
            Assert.Equal(30, places.Count);
            Assert.DoesNotContain(IPAddress.Loopback, places);  // That one is the host, who may do more

            guests.Add(await EnterAsync(AnswerKind.Full));
        }
        finally
        {
            foreach (var guest in guests)
            {
                guest.Link.Close();
                guest.Wire.Dispose();
                await guest.Stream.DisposeAsync();
                await guest.Link.DisposeAsync();
            }
        }
    }

    [Fact]
    public async Task An_address_stays_with_its_guest_even_after_they_are_gone()
    {
        using var level = new UdpClient(new IPEndPoint(IPAddress.Loopback, _server.Ports.Levels[0]));
        var ana = ProfileKey.New();
        var before = await AddressOfAsync(level, ana);

        // In a level her place is kept for a while, and she is known there by her address
        var other = await AddressOfAsync(level, ProfileKey.New());

        Assert.NotEqual(before, other);
        Assert.Equal(before, await AddressOfAsync(level, ana));
    }

    /// <summary>Comes, sends one packet to the level, and is gone again.</summary>
    private async Task<IPAddress> AddressOfAsync(UdpClient level, ProfileKey key)
    {
        var (link, stream, wire) = await EnterAsync(AnswerKind.Welcome, key);
        await WaitUntilAsync(() => _door.Visitors.Count == 1);
        var receiving = level.ReceiveAsync(_stop.Token).AsTask();
        while (await Task.WhenAny(receiving, Task.Delay(100)) != receiving)
        {
            link.TrySend([1, 0], [7]);  // As a game does it: again and again, until the way is open
        }
        var address = (await receiving).RemoteEndPoint.Address;
        link.Close();
        wire.Dispose();
        await stream.DisposeAsync();
        await link.DisposeAsync();
        await WaitUntilAsync(() => _door.Visitors.Count == 0);
        return address;
    }

    [Fact]
    public async Task The_largest_server_can_be_visited_too()
    {
        _server.HaveLevels(new ServerSize(ServerSize.Most).Levels);

        await using var visit = (await VisitAsync((await _door.InviteAsync()))).Value;

        Assert.NotNull(visit);
        Assert.Equal(ServerSize.Most + 1, visit.Ports.Levels.Count);
    }

    [Fact]
    public async Task A_host_cannot_have_a_port_opened_that_belongs_to_the_system()
    {
        _server.HaveLevel(631);

        Assert.Equal(JoinError.OtherVersion, (await VisitAsync((await _door.InviteAsync()))).Error);
    }

    [Fact]
    public async Task A_levels_port_that_another_program_has_gives_way()
    {
        using var other = new UdpClient(new IPEndPoint(IPAddress.Loopback, 0));
        var taken = ((IPEndPoint)other.Client.LocalEndPoint!).Port;
        _server.HaveLevel(taken);

        await using var visit = (await VisitAsync((await _door.InviteAsync()))).Value!;

        Assert.Equal([taken], visit.Ports.Levels);  // As the game hears it from the server
        Assert.NotEqual(taken, Assert.Single(visit.Ports.MovedLevels).Value);
    }

    private async Task<(Quic.QuicLink Link, Quic.QuicByteStream Stream, Wire Wire)> EnterAsync(AnswerKind expected, ProfileKey? key = null)
    {
        var (link, stream) = await KnockAsync(key);
        var wire = new Wire(stream);
        await wire.SendAsync(new Hello(Wire.Version, "Many Guests", null, (await _door.InviteAsync()).Secret.ToArray(), new byte[32], null), _stop.Token);
        Assert.Equal(expected, (await wire.ReceiveAnswerAsync(_stop.Token)).Kind);
        if (expected == AnswerKind.Welcome)
        {
            await wire.SendAsync(MessageKind.Save, ReadOnlyMemory<byte>.Empty, _stop.Token);
            await wire.ReceiveAsync(MessageKind.Kept, _stop.Token);
        }
        return (link, stream, wire);
    }

    [Fact]
    public async Task A_host_that_stops_reading_does_not_hold_the_guest_for_ever()
    {
        HaveProgress();
        var save = LoadSave(AtHome);
        save.Add(new XElement("filler", new string('x', 2_000_000)));  // More than fits on the line before the other side reads
        save.Save(AtHome);
        var key = ProfileKey.New();
        var identity = new Quic.PeerIdentity(key.ToArray());
        await using var listener = Quic.QuicLinkListener.Open(identity, new IPEndPoint(IPAddress.Loopback, 0));
        var code = Invitation.Create([new IPEndPoint(IPAddress.Loopback, listener.Port)], KeyFingerprint.Of(key.PublicKey.Span), DateTimeOffset.UtcNow.AddHours(1));
        var visiting = new FriendVisit(_home.Folders, _home.Get<SavesLock>(), _home.Get<LeftoverServers>(), _home.Get<ISaveStore>(), _home.Get<FriendService>(), new TestLogger<FriendVisit>(_log)) { SendTime = TimeSpan.FromSeconds(1) }
            .StartAsync(_friend, new JoinRequest { Invitation = code }, new Progress<JoinStage>(), _stop.Token);

        await using var link = await listener.AcceptAsync(_stop.Token);
        await using var stream = await link.AcceptStreamAsync(_stop.Token);
        using var wire = new Wire(stream);
        await wire.ReceiveHelloAsync(_stop.Token);
        await wire.SendAsync(new Answer(AnswerKind.Welcome, _friend.Save.Value, 40001, 40002, 40003, [40002], [40004], NeedsSave: true), _stop.Token);

        Assert.Equal(JoinError.ConnectionLost, (await visiting.WaitAsync(TimeSpan.FromSeconds(10))).Error);
    }

    [Fact]
    public async Task On_a_server_with_accounts_the_progress_stays_there()
    {
        HaveProgress();
        var before = await File.ReadAllBytesAsync(AtHome);
        var server = new AccountsOfATest();
        await using var door = await OpenAsync(server);

        await using (var visit = (await VisitAsync(Address(door), text: _ => Assert.Fail("Nothing to say."))).Value!)
        {
            Assert.Equal(server.Account, visit.Account);
            await WaitUntilAsync(() => door.Visitors.Count == 1);
            Assert.Equal("Ana There", door.Visitors[0].Name.Value);  // As her account is called, not her profile
            Assert.True(visit.NeedsRecoveryCode);
            Assert.Equal(server.Recovery.ToCode(), (await visit.NewRecoveryCodeAsync())!.ToCode());
            Assert.False(server.HasConfirmed);
            await visit.ConfirmRecoveryCodeAsync();
            await WaitUntilAsync(() => server.HasConfirmed);
            _host.AddServerSave(server.Account.Value, "Ana There");  // What she wins there
            Assert.True(await visit.LeaveAsync());
        }

        Assert.Equal(before, await File.ReadAllBytesAsync(AtHome));
        Assert.False(File.Exists(AtHost));
        Assert.True(File.Exists(_host.SavePath(server.Account.Value)));
        Assert.False(Directory.Exists(Path.Combine(_home.Folders.Data, "before-visit")));
    }

    [Theory]
    [InlineData(false, false)]
    [InlineData(false, true)]
    [InlineData(true, true)]
    public async Task A_server_that_wants_our_own_progress_is_left(bool staysHere, bool needsSave)
    {
        HaveProgress();
        await using var host = await MaliciousHost.OpenAsync();
        var visiting = VisitAsync(host.Address);
        using var wire = await host.WelcomeAsync(new Answer(AnswerKind.Welcome, _friend.Save.Value, 40001, 40002, 40003, [40002], [40004], needsSave, StaysHere: staysHere), _stop.Token);

        Assert.Equal(KnownSaves.HashOf(null), host.Hello!.Save);  // It does not even hear whether we have any
        Assert.Equal(JoinError.HostSaidNo, (await visiting).Error);
    }

    [Fact]
    public async Task A_server_with_accounts_cannot_write_over_our_own_progress()
    {
        HaveProgress();
        var before = await File.ReadAllBytesAsync(AtHome);
        await using var host = await MaliciousHost.OpenAsync();
        var visiting = VisitAsync(host.Address);
        using var wire = await host.WelcomeAsync(new Answer(AnswerKind.Welcome, _friend.Save.Value, 40001, 40002, 40003, [40002], [40004], StaysHere: true), _stop.Token);
        await using var visit = (await visiting).Value!;

        await wire.SendAsync(MessageKind.Save, before, _stop.Token);

        await Assert.ThrowsAnyAsync<IOException>(async () => await wire.ReceiveAsync(_stop.Token));  // We hang up
        Assert.Equal(before, await File.ReadAllBytesAsync(AtHome));
        Assert.False(await visit.LeaveAsync());
    }

    [Fact]
    public async Task Nobody_is_in_twice_on_one_account()
    {
        await using var door = await OpenAsync(new AccountsOfATest());  // Everybody has the same
        await using var first = (await VisitAsync(Address(door))).Value!;
        await WaitUntilAsync(() => door.Visitors.Count == 1);
        var key = door.Visitors[0].Key;

        // As after a recovery: another key, the same account
        var (link, stream) = await KnockAsync(ProfileKey.New(), door.Port);
        await using var end = link;
        await using var endOfStream = stream;
        using var wire = new Wire(stream);
        await wire.SendAsync(new Hello(Wire.Version, "Ana", null, null, null, null), _stop.Token);
        Assert.Equal(AnswerKind.Welcome, (await wire.ReceiveAnswerAsync(_stop.Token)).Kind);

        Assert.NotEqual(key, Assert.Single(door.Visitors).Key);
    }

    /// <summary>Says what the test wants, whatever is right.</summary>
    private sealed class MaliciousHost : IAsyncDisposable
    {
        public ProfileKey Key { get; } = ProfileKey.New();

        private Quic.QuicLinkListener _listener = null!;
        private Quic.QuicLink? _link;
        private Quic.QuicByteStream? _stream;

        public Hello? Hello { get; private set; }

        public ServerAddress Address => ServerAddress.TryCreate("127.0.0.1", _listener.Port, KeyFingerprint.Of(Key.PublicKey.Span), out var address) ? address : throw new InvalidOperationException();

        public static Task<MaliciousHost> OpenAsync(int port = 0)
        {
            var host = new MaliciousHost();
            host._listener = Quic.QuicLinkListener.Open(new Quic.PeerIdentity(host.Key.ToArray()), new IPEndPoint(IPAddress.Loopback, port));
            return Task.FromResult(host);
        }

        public async Task<Wire> WelcomeAsync(Answer answer, CancellationToken cancellation, int skip = 0)
        {
            for (; skip > 0; --skip)
            {
                await (await _listener.AcceptAsync(cancellation)).DisposeAsync();  // They hung up
            }
            _link = await _listener.AcceptAsync(cancellation);
            _stream = await _link.AcceptStreamAsync(cancellation);
            var wire = new Wire(_stream);
            Hello = await wire.ReceiveHelloAsync(cancellation);
            await wire.SendAsync(answer, cancellation);
            return wire;
        }

        public async ValueTask DisposeAsync()
        {
            if (_stream is not null)
            {
                await _stream.DisposeAsync();
            }
            if (_link is not null)
            {
                await _link.DisposeAsync();
            }
            await _listener.DisposeAsync();
        }
    }

    [Fact]
    public async Task Who_is_muted_stays_so_after_coming_back()
    {
        var server = new AccountsOfATest { MutedUntil = DateTimeOffset.UtcNow.AddMinutes(30) };
        await using var door = await OpenAsync(server);
        await using var visit = (await VisitAsync(Address(door))).Value!;
        await visit.NewTicketAsync();

        var muted = Assert.Single(_server.Muted);
        Assert.Equal(server.Account, muted.Save);
        Assert.InRange(muted.Length!.Value.TotalMinutes, 29, 30);

        await door.MuteAsync(door.Visitors[0].Key, null);
        Assert.Contains((server.Account, null), _server.Muted);
        await door.MuteAsync(KeyFingerprint.Of(ProfileKey.New().PublicKey.Span), TimeSpan.FromHours(1));  // Not here
        Assert.Equal(2, _server.Muted.Count);
    }

    [Fact]
    public async Task Whoever_does_not_come_back_after_their_line_broke_does_not_stay_in_the_game_servers_hands()
    {
        var server = new AccountsOfATest();
        await using var door = await OpenAsync(server, new Hasty());
        var key = ProfileKey.New();
        await BreakOffAsync();
        await WaitUntilAsync(() => _server.Released.Contains(server.Account));

        // Who is back in time stays
        var before = _server.Released.Count;
        await BreakOffAsync();
        var (link, stream, wire) = await ComeInAsync();
        await Task.Delay(Hasty.PlaceStays * 2);
        Assert.Equal(before, _server.Released.Count);

        // And nobody gets to send anything large once they are in
        try
        {
            await wire.SendAsync(MessageKind.Save, new byte[100_000], _stop.Token);
        }
        catch (IOException)
        {
            // The host had seen enough before all of it was on its way
        }
        await WaitUntilAsync(() => door.Visitors.Count == 0);
        wire.Dispose();
        await stream.DisposeAsync();
        await link.DisposeAsync();

        async Task BreakOffAsync()
        {
            var (link, stream, wire) = await ComeInAsync();
            link.Close();
            wire.Dispose();
            await stream.DisposeAsync();
            await link.DisposeAsync();
            await WaitUntilAsync(() => door.Visitors.Count == 0);
        }

        async Task<(Quic.QuicLink, Stream, Wire)> ComeInAsync()
        {
            var (link, stream) = await KnockAsync(key, door.Port);
            var wire = new Wire(stream);
            await wire.SendAsync(new Hello(Wire.Version, "Ana", null, null, null, null), _stop.Token);
            Assert.Equal(AnswerKind.Welcome, (await wire.ReceiveAnswerAsync(_stop.Token)).Kind);
            return (link, stream, wire);
        }
    }

    /// <summary>For which five minutes are one second.</summary>
    private sealed class Hasty : TimeProvider
    {
        public static readonly TimeSpan PlaceStays = TimeSpan.FromSeconds(1);

        public override ITimer CreateTimer(TimerCallback callback, object? state, TimeSpan dueTime, TimeSpan period) =>
            base.CreateTimer(callback, state, dueTime == OpenDoor.PlaceStays ? PlaceStays : dueTime, period);
    }

    [Fact]
    public async Task What_the_host_says_about_a_ban_arrives_without_tricks()
    {
        var until = new DateTimeOffset(2027, 1, 3, 12, 0, 0, TimeSpan.Zero);
        await using var door = await OpenAsync(new AccountsOfATest { Answer = new Admission.Refused(Refusal.Banned, "insults\n\u202Eothers", until) });
        HostWord? heard = null;

        var error = (await VisitAsync(Address(door), text: word => heard = word)).Error;

        Assert.Equal((JoinError.Banned, new HostWord("insultsothers", until)), (error, heard));
    }

    [Fact]
    public async Task Who_is_banned_in_the_moment_of_coming_in_is_not_in()
    {
        var server = new AccountsOfATest { IsBannedMeanwhile = true };
        await using var door = await OpenAsync(server);

        Assert.Equal(JoinError.ConnectionLost, (await VisitAsync(Address(door))).Error);

        await WaitUntilAsync(() => door.Visitors.Count == 0);
    }

    [Fact]
    public async Task A_name_is_enough_and_from_then_on_the_server_has_to_be_the_same()
    {
        var server = new AccountsOfATest();
        await using var door = await OpenAsync(server);
        Assert.True(ServerAddress.TryRead($"127.0.0.1:{door.Port}", out var name));
        await using (var visit = (await VisitAsync(name)).Value!)
        {
            Assert.True(await visit.LeaveAsync());
        }
        await using (var again = (await VisitAsync(name)).Value!)
        {
            Assert.True(await again.LeaveAsync());
        }

        // Somebody else answers in its place
        await door.DisposeAsync();
        await using var other = await MaliciousHost.OpenAsync(name.Port);
        Assert.Equal(JoinError.ServerChanged, (await VisitAsync(name)).Error);
        Assert.Null(other.Hello);

        // The admin says that it was set up anew
        var visiting = VisitAsync(name, trustsNewKey: true);
        using var wire = await other.WelcomeAsync(new Answer(AnswerKind.Welcome, _friend.Save.Value, 40001, 40002, 40003, [40002], [40004], StaysHere: true), _stop.Token, skip: 1);
        await using (var there = (await visiting).Value!)
        {
        }
        Assert.Equal(KeyFingerprint.Of(other.Key.PublicKey.Span), await new KnownServers(_home.Folders).FindAsync(name, _stop.Token));
    }

    [Fact]
    public async Task A_server_that_poses_as_ours_learns_no_recovery_code()
    {
        var code = RecoveryCode.New();
        await using var host = await MaliciousHost.OpenAsync();
        Assert.True(ServerAddress.TryCreate("127.0.0.1", host.Address.Port, null, out var name));
        var visiting = VisitAsync(name, recovery: code);
        using var wire = await host.WelcomeAsync(new Answer(AnswerKind.WrongRecoveryCode), _stop.Token);
        Assert.Equal(JoinError.WrongRecoveryCode, (await visiting).Error);

        // What it got is worth nothing at the real server, whoever brings it
        var (real, player) = (KeyFingerprint.Of(_hostProfile.Key.PublicKey.Span), KeyFingerprint.Of(_friend.Key.PublicKey.Span));
        Assert.Equal(code.Hash, host.Hello!.Recovery!.Check(host.Address.Key!, player));
        Assert.Null(host.Hello.Recovery.Check(real, player));
        Assert.Null(host.Hello.Recovery.Check(real, host.Address.Key!));
    }

    [Fact]
    public async Task The_door_hears_of_a_recovery_code_only_if_the_proof_is_right()
    {
        var server = new AccountsOfATest();
        await using var door = await OpenAsync(server);
        var code = RecoveryCode.New();
        await using (var visit = (await VisitAsync(Address(door), recovery: code)).Value!)
        {
            Assert.Equal(code.Hash, server.Recovered);
        }
        var (link, stream) = await KnockAsync(ProfileKey.New(), door.Port);
        await using var end = link;
        await using var endOfStream = stream;
        using var wire = new Wire(stream);

        // Taken from her and brought by somebody else
        var stolen = RecoveryProof.Of(code, Address(door).Key!, KeyFingerprint.Of(_friend.Key.PublicKey.Span));
        await wire.SendAsync(new Hello(Wire.Version, "Thief", null, null, null, null, null, stolen), _stop.Token);

        Assert.Equal(AnswerKind.WrongRecoveryCode, (await wire.ReceiveAnswerAsync(_stop.Token)).Kind);
    }

    [Fact]
    public async Task An_address_whose_name_leads_nowhere_is_not_reached()
    {
        Assert.True(ServerAddress.TryCreate("nowhere.invalid", 42200, KeyFingerprint.Of(ProfileKey.New().PublicKey.Span), out var address));

        Assert.Equal(JoinError.NotReached, (await VisitAsync(address)).Error);
    }

    private ServerAddress Address(IOpenDoor door) =>
        ServerAddress.TryCreate("127.0.0.1", door.Port, KeyFingerprint.Of(_hostProfile.Key.PublicKey.Span), out var address) ? address : throw new InvalidOperationException();

    private async Task<IOpenDoor> OpenAsync(IEntry entry, TimeProvider? clock = null) => (await new FriendDoor(_size, new DoorPort(0, IsFixed: false), _host.Folders, _host.Get<ISaveStore>(), new NoRouter(), clock ?? TimeProvider.System,
        new TestLogger<FriendDoor>(_log)) { Networks = IPAddress.Loopback }.OpenAsync(_hostProfile, _fleets, entry, _stop.Token)).Value!;

    private Task<Phylum.Launcher.Application.Common.Result<IVisit, JoinError>> VisitAsync(ServerAddress address, Action<HostWord>? text = null, RecoveryCode? recovery = null, bool trustsNewKey = false) =>
        new FriendVisit(_home.Folders, _home.Get<SavesLock>(), _home.Get<LeftoverServers>(), _home.Get<ISaveStore>(), _home.Get<FriendService>(), new TestLogger<FriendVisit>(_log))
            .StartAsync(_friend, new JoinRequest { Address = address, HostSays = text, Recovery = recovery, TrustsNewKey = trustsNewKey }, new Progress<JoinStage>(), _stop.Token);

    /// <summary>Everybody has the same account.</summary>
    private sealed class AccountsOfATest : IEntry
    {
        public SaveKey Account { get; } = SaveKey.NewAccount();

        public RecoveryCode Recovery { get; } = RecoveryCode.New();

        public Admission? Answer { get; init; }

        public bool IsBannedMeanwhile { get; init; }

        public Task<bool> IsWelcomeAsync(KeyFingerprint key, CancellationToken cancellation) => Task.FromResult(!IsBannedMeanwhile);

        public string? Recovered { get; private set; }

        public Task<Admission> AskAsync(Caller caller, CancellationToken cancellation)
        {
            Recovered = caller.RecoveryHash ?? Recovered;
            return Task.FromResult(Answer ?? new Admission.Welcome(Account, Name("Ana There"), StaysHere: true, NeedsRecoveryCode: true, MutedUntil: MutedUntil));
        }

        public DateTimeOffset? MutedUntil { get; init; }

        public bool HasAccounts => true;

        public TimeSpan CodeLasts => TimeSpan.FromHours(1);

        public bool HasCode => true;

        public event Action? CodeEnded { add { } remove { } }

        public Task ExpectAsync(Invitation invitation, CancellationToken cancellation) => Task.CompletedTask;

        public void Forget(KeyFingerprint key)
        {
        }

        public Task<RecoveryCode?> NewRecoveryCodeAsync(KeyFingerprint key, CancellationToken cancellation) => Task.FromResult<RecoveryCode?>(Recovery);

        public bool HasConfirmed { get; private set; }

        public Task ConfirmRecoveryCodeAsync(KeyFingerprint key, CancellationToken cancellation)
        {
            HasConfirmed = true;
            return Task.CompletedTask;
        }
    }

    [Fact]
    public async Task A_guest_cannot_call_as_often_as_they_like()
    {
        var key = ProfileKey.New();
        using (var level = new UdpClient(new IPEndPoint(IPAddress.Loopback, _server.Ports.Levels[0])))
        {
            Assert.NotNull(await AddressOfAsync(level, key));  // Invited, let in and gone again
        }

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
    public async Task The_looks_of_changed_heroes_travel_there_and_back()
    {
        HaveProgress();
        var before = Look(4, content: 1);
        ChangeHero(AtHome, _home, before, number: 3);  // As older versions counted them

        await using (var visit = (await VisitAsync((await _door.InviteAsync()))).Value!)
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

        await using var visit = (await VisitAsync((await _door.InviteAsync()))).Value!;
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
        await wire.SendAsync(new Hello(Wire.Version, "Painter", null, (await _door.InviteAsync()).Secret.ToArray(), new byte[32], null), _stop.Token);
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
        var save = LoadSave(path);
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

    private static string VersionAt(string path) => LoadSave(path).Element("creatures")!.Element("creature")!.Element("version")!.Value;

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
        await using var visit = (await VisitAsync((await _door.InviteAsync()))).Value!;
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
        var invitation = (await _door.InviteAsync());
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
        var right = (await _door.InviteAsync());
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
        var save = LoadSave(AtHost);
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
        var invitation = (await _door.InviteAsync());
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
            await WaitUntilAsync(() => LoadSave(AtHost).Element("account")!.Element("chain_progression")!.Value == "7");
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
        await using (var visit = (await VisitAsync((await _door.InviteAsync()))).Value!)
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
        await using (var visit = (await VisitAsync((await _door.InviteAsync()))).Value!)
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
        var invitation = (await _door.InviteAsync());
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
        await using var visit = (await VisitAsync((await _door.InviteAsync()))).Value!;
        await WaitUntilAsync(() => _door.Visitors.Count == 1 && File.Exists(AtHost));
        _server.LetsGo = false;

        Assert.False(await visit.LeaveAsync());
    }

    [Fact]
    public async Task Visits_that_changed_nothing_do_not_push_out_the_copies_that_matter()
    {
        HaveProgress();
        var invitation = (await _door.InviteAsync());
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
        var invitation = (await _door.InviteAsync());
        await using (var visit = (await VisitAsync(invitation)).Value!)
        {
            Assert.True(await visit.LeaveAsync());
        }
        await WaitUntilAsync(() => _door.Visitors.Count == 0);
        await File.WriteAllTextAsync(AtHost, "<us", _stop.Token);

        await using var again = (await VisitAsync(invitation)).Value!;
        await WaitUntilAsync(() => new FileInfo(AtHost).Length > 3);
        Assert.Equal("7", LoadSave(AtHost).Element("account")!.Element("chain_progression")!.Value);
    }

    [Fact]
    public async Task Two_friends_of_one_name_never_have_the_same_one_here()
    {
        using var otherHome = new TemporaryFolders();
        var other = Profile.Create(_friend.Name);
        var invitation = (await _door.InviteAsync());
        await using (var visit = (await VisitAsync(invitation)).Value!)
        {
            await WaitUntilAsync(() => _door.Visitors.Count == 1);
            Assert.Equal("Silver Gecko", _door.Visitors[0].Name.Value);
            // Their line breaks. The server still has them under this name
        }
        await WaitUntilAsync(() => _door.Visitors.Count == 0);
        var start = await new FriendVisit(otherHome.Folders, otherHome.Get<SavesLock>(), otherHome.Get<LeftoverServers>(), otherHome.Get<ISaveStore>(), otherHome.Get<FriendService>(), new TestLogger<FriendVisit>(_log))
            .StartAsync(other, new JoinRequest { Invitation = await _door.InviteAsync() }, new Progress<JoinStage>(), _stop.Token);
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

    private string LevelsAtHome() => LoadSave(AtHome).Element("account")!.Element("chain_progression")!.Value;

    private static Invitation WithPlaces(Invitation right, IReadOnlyList<IPEndPoint> places) =>
        (Invitation)Activator.CreateInstance(typeof(Invitation), System.Reflection.BindingFlags.Instance | System.Reflection.BindingFlags.NonPublic, null, [places, right.Host, right.Secret.ToArray(), right.Expires, right.IsServers], null)!;

    /// <summary>The launchers may be putting a new one in its place at this very moment, and Windows then refuses to open it.</summary>
    private static XElement LoadSave(string path)
    {
        for (var tries = 50; ; --tries)
        {
            try
            {
                using var file = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete);
                return XElement.Load(file);
            }
            catch (Exception fault) when (tries > 0 && OperatingSystem.IsWindows() && fault is (IOException or UnauthorizedAccessException) and not FileNotFoundException)
            {
                Thread.Sleep(20);
            }
        }
    }

    private static void SetLevels(string path, int levels)
    {
        var save = LoadSave(path);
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

        private IReadOnlyList<int> _levels = [];

        public SilentServer()
        {
            _listener.Start();
            HaveLevels(1);
        }

        /// <summary>On ports that are free: a real one may run on this computer.</summary>
        public void HaveLevels(int count)
        {
            var probes = Enumerable.Range(0, count).Select(_ => new UdpClient(new IPEndPoint(IPAddress.Loopback, 0))).ToList();
            _levels = [.. probes.Select(probe => ((IPEndPoint)probe.Client.LocalEndPoint!).Port)];
            probes.ForEach(probe => probe.Dispose());
        }

        public void HaveLevel(int port) => _levels = [port];

        public ConcurrentBag<(Player Player, SignInTicket Ticket)> Admitted { get; } = [];

        public ServerPorts Ports => new(((IPEndPoint)_listener.LocalEndpoint).Port, ((IPEndPoint)_listener.LocalEndpoint).Port) { Connections = [((IPEndPoint)_listener.LocalEndpoint).Port], Quality = 36600, Levels = _levels };

        public Task<bool> AnswersAsync(CancellationToken cancellation) => Task.FromResult(true);

        public void Kill() { }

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

        public ConcurrentBag<(SaveKey Save, TimeSpan? Length)> Muted { get; } = [];

        public IGuestLine OpenLine(IPAddress from) => new LocalLine(Ports, from);

        public Task SayAsync(string text) => Task.CompletedTask;

        public Task MuteAsync(SaveKey save, TimeSpan? length)
        {
            Muted.Add((save, length));
            return Task.CompletedTask;
        }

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
