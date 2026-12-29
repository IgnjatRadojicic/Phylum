using System.Net;
using Phylum.Launcher.Application.Common;
using Phylum.Launcher.Application.Friends;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Launcher.Infrastructure.Friends;
using Phylum.Launcher.Infrastructure.Playing;

namespace Phylum.Launcher.Infrastructure.Tests.Friends;

/// <summary>Friends need no code.</summary>
public sealed partial class VisitTests
{
    private FriendService AtTheHost => _host.Get<FriendService>();

    private FriendService AtTheFriend => _home.Get<FriendService>();

    private KeyFingerprint Me => KeyFingerprint.Of(_friend.Key.PublicKey.Span);

    private FriendVisit Visits() => new(_home.Folders, _home.Get<SavesLock>(), _home.Get<LeftoverServers>(), _home.Get<ISaveStore>(), AtTheFriend, new TestLogger<FriendVisit>(_log));

    /// <summary>Without a code, with what the friend's own list says.</summary>
    private Task<Result<IVisit, JoinError>> VisitAsync(FriendEntry host) => Visits().StartAsync(_friend, new JoinRequest { Friend = host }, new Progress<JoinStage>(), _stop.Token);

    private async Task<FriendEntry> BecomeFriendsAsync()
    {
        _answer = HostAnswer.AddFriend;
        await using (var visit = (await VisitAsync((await _door.InviteAsync()))).Value!)
        {
        }
        _answer = HostAnswer.LetIn;
        await WaitUntilAsync(() => _door.Visitors.Count == 0);
        return Assert.Single(await AtTheFriend.GetAsync(_friend.Id));
    }

    [Fact]
    public async Task Friends_know_each_other_and_need_no_code_the_next_day()
    {
        var host = await BecomeFriendsAsync();
        var friend = Assert.Single(await AtTheHost.GetAsync(_hostProfile.Id));

        Assert.Equal(("Lunar Raptor", KeyFingerprint.Of(_hostProfile.Key.PublicKey.Span)), (host.Name.Value, host.Key));
        Assert.Equal(("Silver Gecko", Me, _friend.Picture), (friend.Name.Value, friend.Key, friend.Picture));
        Assert.Equal(new IPEndPoint(IPAddress.Loopback, 42200), friend.Places[0]);  // Where their own door would be
        await _door.DisposeAsync();
        _door = await OpenAsync();

        // The door of a test has another port each time. A real one keeps it
        await using var again = (await VisitAsync(host with { Places = (await _door.InviteAsync()).Places })).Value!;

        Assert.Equal([VisitorPast.None, VisitorPast.Friend], _asked.Select(visitor => visitor.Past));
        Assert.Equal((await _door.InviteAsync()).Places[0], (await AtTheFriend.GetAsync(_friend.Id))[0].Places[0]);
    }

    [Fact]
    public async Task Whoever_is_let_in_once_is_no_friend_and_learns_nothing_without_a_code()
    {
        var invitation = (await _door.InviteAsync());
        await using (var visit = (await VisitAsync(invitation)).Value!)
        {
        }
        await _door.DisposeAsync();
        _door = await OpenAsync();

        Assert.Empty(await AtTheHost.GetAsync(_hostProfile.Id));
        Assert.Empty(await AtTheFriend.GetAsync(_friend.Id));
        var (link, stream) = await KnockAsync(_friend.Key);
        using var wire = new Wire(stream);
        await wire.SendAsync(new Hello(Wire.Version, "Silver Gecko", null, null, null, null), _stop.Token);
        Assert.Equal(new Answer(AnswerKind.NotAFriend), await wire.ReceiveAnswerAsync(_stop.Token));
        await link.DisposeAsync();
        Assert.Single(_asked);
    }

    [Fact]
    public async Task Removed_by_one_the_other_notices_at_the_next_visit()
    {
        var host = await BecomeFriendsAsync();
        await AtTheHost.RemoveAsync(_hostProfile.Id, Me);
        await _door.DisposeAsync();
        _door = await OpenAsync();

        Assert.Equal(JoinError.NotAFriend, (await VisitAsync(host with { Places = (await _door.InviteAsync()).Places })).Error);

        Assert.Empty(await AtTheFriend.GetAsync(_friend.Id));
        Assert.Single(_asked);
    }

    [Fact]
    public async Task Whoever_is_removed_after_a_visit_does_not_come_in_again_that_evening()
    {
        var host = await BecomeFriendsAsync();
        var invitation = (await _door.InviteAsync());
        host = host with { Places = invitation.Places };

        await AtTheHost.RemoveAsync(_hostProfile.Id, Me);

        // The door still knows them from this evening, and nobody has told it anything
        Assert.Equal(JoinError.NotAFriend, (await VisitAsync(host)).Error);
        Assert.Single(_asked);
        // With the code they are asked about like anybody else
        await using var again = (await VisitAsync(invitation)).Value!;
        Assert.Equal(VisitorPast.WasHere, _asked[1].Past);
    }

    [Fact]
    public async Task A_friend_may_ask_again_after_a_no_but_not_after_being_sent_away()
    {
        var host = await BecomeFriendsAsync();
        await _door.DisposeAsync();
        _door = await OpenAsync();
        host = host with { Places = (await _door.InviteAsync()).Places };
        _asked.Clear();

        _answer = HostAnswer.Refuse;
        for (var i = 0; i < 4; ++i)
        {
            Assert.Equal(JoinError.HostSaidNo, (await VisitAsync(host)).Error);
        }
        Assert.Equal(4, _asked.Count);
        Assert.True(_door.HasCode);  // It has nothing to do with the code
        _answer = HostAnswer.LetIn;
        await using (var visit = (await VisitAsync(host)).Value!)
        {
            await _door.RemoveAsync(Me);
        }

        Assert.Equal(JoinError.HostSaidNo, (await VisitAsync(host)).Error);
        Assert.Equal(5, _asked.Count);
        Assert.Single(await AtTheHost.GetAsync(_hostProfile.Id));
    }

    [Fact]
    public async Task A_friends_name_with_another_key_opens_nothing()
    {
        await BecomeFriendsAsync();
        var (link, stream) = await KnockAsync(ProfileKey.New());
        using var wire = new Wire(stream);

        await wire.SendAsync(new Hello(Wire.Version, "Silver Gecko", null, null, null, null), _stop.Token);

        Assert.Equal(AnswerKind.NotAFriend, (await wire.ReceiveAnswerAsync(_stop.Token)).Kind);
        await link.DisposeAsync();
    }

    [Fact]
    public async Task A_look_tells_whether_the_door_is_open_and_disturbs_nobody()
    {
        var host = await BecomeFriendsAsync() with { Places = (await _door.InviteAsync()).Places };
        _asked.Clear();

        for (var i = 0; i < 8; ++i)  // More than one address may have open at a time
        {
            Assert.True(await Visits().IsOpenAsync(_friend, host, _stop.Token));
        }
        Assert.Empty(_asked);
        var other = KeyFingerprint.Of(ProfileKey.New().PublicKey.Span);
        Assert.False(await Visits().IsOpenAsync(_friend, host with { Key = other }, _stop.Token));
        await _door.DisposeAsync();
        Assert.False(await Visits().IsOpenAsync(_friend, host, _stop.Token));
    }

    [Fact]
    public async Task A_friend_whose_server_suddenly_has_accounts_is_not_visited()
    {
        await using var host = await MaliciousHost.OpenAsync();
        var friend = new FriendEntry(host.Address.Key!, Name("Lunar Raptor"), null, [new IPEndPoint(IPAddress.Loopback, host.Address.Port)]);

        var visiting = VisitAsync(friend);
        using var wire = await host.WelcomeAsync(new Answer(AnswerKind.Welcome, _friend.Save.Value, 40001, 40002, 40003, [40002], [40004], StaysHere: true), _stop.Token);

        Assert.Equal(JoinError.HostSaidNo, (await visiting).Error);
    }

    [Fact]
    public async Task A_server_with_an_address_hears_nothing_of_our_home_and_becomes_no_friend()
    {
        await using var host = await MaliciousHost.OpenAsync();
        var visiting = VisitAsync(host.Address);
        using var wire = await host.WelcomeAsync(new Answer(AnswerKind.Welcome, _friend.Save.Value, 40001, 40002, 40003, [40002], [40004], StaysHere: true, IsFriend: true, HostName: "Your Friend"), _stop.Token);
        await using var visit = (await visiting).Value!;

        Assert.Null(host.Hello!.Places);
        Assert.Empty(await AtTheFriend.GetAsync(_friend.Id));
    }

    [Fact]
    public async Task A_code_says_whether_it_is_a_servers_and_that_one_hears_nothing_of_our_home_either()
    {
        HaveProgress();
        await using var host = await MaliciousHost.OpenAsync();
        var fromServer = Invitation.Create([new IPEndPoint(IPAddress.Loopback, host.Address.Port)], host.Address.Key!, DateTimeOffset.UtcNow.AddHours(1), isServers: true);
        var visiting = VisitAsync(fromServer);
        using (var wire = await host.WelcomeAsync(new Answer(AnswerKind.Welcome, _friend.Save.Value, 40001, 40002, 40003, [40002], [40004], StaysHere: true), _stop.Token))
        {
            await using var visit = (await visiting).Value!;
            Assert.Null(host.Hello!.Places);
            Assert.Equal(KnownSaves.HashOf(null), host.Hello.Save);
            Assert.Equal(fromServer.Secret.ToArray(), host.Hello.Secret);
        }

        // The door of a server makes such codes, and one at home does not
        await using var door = await OpenAsync(new AccountsOfATest());
        Assert.True((await door.InviteAsync()).IsServers);
        Assert.False((await _door.InviteAsync()).IsServers);
    }

    [Fact]
    public async Task Whoever_is_taken_off_the_list_while_the_host_is_asked_comes_in_only_this_once()
    {
        var host = await BecomeFriendsAsync();
        await _door.DisposeAsync();
        var answer = new TaskCompletionSource<HostAnswer>();
        _asked.Clear();
        _door = await OpenAsync((visitor, _) =>
        {
            _asked.Add(visitor);
            return answer.Task;
        });
        var visiting = VisitAsync(host with { Places = (await _door.InviteAsync()).Places });
        await WaitUntilAsync(() => _asked.Count == 1);

        await AtTheHost.RemoveAsync(_hostProfile.Id, Me);
        answer.SetResult(HostAnswer.LetIn);

        await using var visit = (await visiting).Value!;
        Assert.Empty(await AtTheHost.GetAsync(_hostProfile.Id));
        Assert.Empty(await AtTheFriend.GetAsync(_friend.Id));
    }

    [Fact]
    public async Task Whoever_is_sent_away_while_the_host_is_asked_does_not_get_in()
    {
        var answer = new TaskCompletionSource<HostAnswer>();
        await _door.DisposeAsync();
        _door = await OpenAsync((visitor, _) =>
        {
            _asked.Add(visitor);
            return answer.Task;
        });
        var visiting = VisitAsync(await _door.InviteAsync());
        await WaitUntilAsync(() => _asked.Count == 1);

        await _door.RemoveAsync(Me);
        answer.SetResult(HostAnswer.LetIn);

        Assert.Equal(JoinError.HostSaidNo, (await visiting).Error);
        Assert.Empty(_door.Visitors);
    }

    [Theory]
    [InlineData("192.168.1.7:42200", true)]
    [InlineData("100.75.21.75:42200", true)]
    [InlineData("9.8.7.6:42200", false)]  // The host sees that one
    [InlineData("192.168.1.1:80", false)]
    [InlineData("192.168.1.9:9100", false)]
    [InlineData("nowhere", false)]
    public void What_a_caller_says_about_their_places_is_not_all_believed(string told, bool isTaken) =>
        Assert.Equal(isTaken ? ["9.9.9.9:42200", told] : ["9.9.9.9:42200"], FriendDoor.PlacesOf(IPAddress.Parse("9.9.9.9"), [told]).Select(place => place.ToString()));
}
