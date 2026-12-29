using System.Collections.Concurrent;
using System.Net;
using Phylum.Launcher.Application.Common;
using Phylum.Launcher.Application.Friends;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Launcher.Infrastructure.Friends;
using Phylum.Launcher.Infrastructure.Playing;

namespace Phylum.Launcher.Infrastructure.Tests.Friends;

/// <summary>A server with more than one fleet: players choose where they go.</summary>
public sealed partial class VisitTests
{
    private Task<Result<IVisit, JoinError>> VisitAsync(Guest who, Func<FleetMenu, CancellationToken, Task<int>>? choose = null, CancellationToken? stop = null) =>
        new FriendVisit(who.Home.Folders, who.Home.Get<SavesLock>(), who.Home.Get<LeftoverServers>(), who.Home.Get<ISaveStore>(), who.Home.Get<FriendService>(), new TestLogger<FriendVisit>(_log))
            .StartAsync(who.Profile, new JoinRequest { Invitation = who.Invitation, ChooseFleet = choose }, new Progress<JoinStage>(), stop ?? _stop.Token);

    private (IOpenDoor Door, Invitation Code)? _shared;

    /// <summary>All with the same code: a new one would end the one before.</summary>
    private async Task<Guest> InviteAsync(string name)
    {
        if (_shared is not { } shared || shared.Door != _door)
        {
            _shared = shared = (_door, await _door.InviteAsync());
        }
        return new(new TemporaryFolders(), Profile.Create(Name(name)), shared.Code);
    }

    private sealed record Guest(TemporaryFolders Home, Profile Profile, Invitation Invitation) : IDisposable
    {
        public void Dispose() => Home.Dispose();
    }

    [Fact]
    public async Task With_one_fleet_nobody_is_asked()
    {
        using var ana = await InviteAsync("Ana");

        await using var visit = (await VisitAsync(ana, (_, _) => throw new InvalidOperationException("Asked"))).Value!;

        Assert.Equal(["Ana"], Assert.Single(_door.Fleets).Players);
    }

    [Fact]
    public async Task With_several_a_player_sees_who_is_where_and_gets_into_the_one_they_choose()
    {
        using var other = new SilentServer();
        var beta = _fleets.Add("Beta", other);
        using Guest ana = await InviteAsync("Ana"), ben = await InviteAsync("Ben");

        await using var hers = (await VisitAsync(ana, (menu, _) =>
        {
            Assert.Equal([("", 3, 0), ("Beta", 3, 0)], menu.Fleets.Select(fleet => (fleet.Name, fleet.Places, fleet.Players.Count)));
            Assert.False(menu.IsAgain);
            return Task.FromResult(beta.Id);
        })).Value!;
        await using var his = (await VisitAsync(ben, (menu, _) => Task.FromResult(menu.Fleets.Single(fleet => !fleet.Players.Contains("Ana")).Id))).Value!;
        await hers.NewTicketAsync();
        await his.NewTicketAsync();

        Assert.Equal([["Ben"], ["Ana"]], _door.Fleets.Select(fleet => fleet.Players));
        Assert.Equal(("Ben", "Ana"), (Assert.Single(_server.Admitted).Player.Name.Value, Assert.Single(other.Admitted).Player.Name.Value));
        Assert.Equal((_server.Ports.Web, other.Ports.Web), (his.Ports.Web, hers.Ports.Web));

        await _door.MuteAsync(KeyFingerprint.Of(ana.Profile.Key.PublicKey.Span), TimeSpan.FromMinutes(1));
        Assert.Equal((0, 1), (_server.Muted.Count, other.Muted.Count));
    }

    [Fact]
    public async Task The_list_changes_while_a_player_thinks_and_they_are_asked_again_if_theirs_is_gone()
    {
        using SilentServer second = new(), third = new();
        var beta = _fleets.Add("Beta", second);
        using var ana = await InviteAsync("Ana");
        var asked = new ConcurrentQueue<bool>();

        await using var visit = (await VisitAsync(ana, async (menu, stop) =>
        {
            asked.Enqueue(menu.IsAgain);
            if (menu.IsAgain)
            {
                Assert.DoesNotContain(menu.Fleets, fleet => fleet.Id == beta.Id);
                return menu.Fleets[^1].Id;
            }
            var hasChanged = new TaskCompletionSource();
            menu.Changed += () => hasChanged.TrySetResult();
            _fleets.Add("Gamma", third);
            await hasChanged.Task.WaitAsync(stop);
            Assert.Equal(["", "Beta", "Gamma"], menu.Fleets.Select(fleet => fleet.Name));
            _fleets.Remove(beta);  // It crashes at the very moment in which she clicks on it
            return beta.Id;
        })).Value!;

        Assert.Equal([false, true], asked);
        Assert.Equal(["Ana"], _door.Fleets.Single(fleet => fleet.Name == "Gamma").Players);
    }

    [Fact]
    public async Task A_full_fleet_lets_nobody_in_and_the_last_place_is_given_once()
    {
        await _door.DisposeAsync();
        _size = new ServerSize(1);
        _door = await OpenAsync();
        using var other = new SilentServer();
        var beta = _fleets.Add("Beta", other);
        using Guest ana = await InviteAsync("Ana"), ben = await InviteAsync("Ben"), cleo = await InviteAsync("Cleo");
        var bothChose = new CountdownEvent(2);

        Task<Result<IVisit, JoinError>> AtOnceAsync(Guest who) => VisitAsync(who, async (menu, stop) =>
        {
            if (menu.IsAgain)
            {
                return menu.Fleets.First(fleet => !fleet.IsFull).Id;
            }
            bothChose.Signal();
            await Task.Run(() => bothChose.Wait(stop), stop);
            return beta.Id;
        });
        var visits = await Task.WhenAll(AtOnceAsync(ana), AtOnceAsync(ben));

        Assert.All(_door.Fleets, fleet => Assert.Single(fleet.Players));
        // The third waits in front of the list until somebody leaves
        var waiting = VisitAsync(cleo);
        await Task.Delay(500);
        Assert.False(waiting.IsCompleted);
        await visits[0].Value!.LeaveAsync();
        await visits[0].Value!.DisposeAsync();
        await using var hers = (await waiting).Value!;
        Assert.Contains(_door.Fleets, fleet => fleet.Players.Contains("Cleo"));
        await visits[1].Value!.DisposeAsync();
        bothChose.Dispose();
    }

    [Fact]
    public async Task Whoever_comes_back_is_led_to_where_they_were()
    {
        using var other = new SilentServer();
        var beta = _fleets.Add("Beta", other);
        using var ana = await InviteAsync("Ana");
        await using (var visit = (await VisitAsync(ana, (_, _) => Task.FromResult(beta.Id))).Value!)
        {
            // The line breaks
        }

        await using var again = (await VisitAsync(ana)).Value!;

        Assert.Equal(["Ana"], _door.Fleets[1].Players);
    }

    [Fact]
    public async Task Only_those_in_a_fleet_that_crashed_are_sent_home()
    {
        using var other = new SilentServer();
        var beta = _fleets.Add("Beta", other);
        using Guest ana = await InviteAsync("Ana"), ben = await InviteAsync("Ben");
        await using var hers = (await VisitAsync(ana, (menu, _) => Task.FromResult(menu.Fleets[0].Id))).Value!;
        await using var his = (await VisitAsync(ben, (_, _) => Task.FromResult(beta.Id))).Value!;
        await his.NewTicketAsync();  // So he is really in

        _fleets.Remove(beta);
        await _door.SendHomeAsync(other);

        Assert.True(await his.LeaveAsync());  // He has his goodbye already
        await WaitUntilAsync(() => _door.Visitors.Count == 1);
        Assert.Equal("Ana", _door.Visitors[0].Name.Value);
    }

    [Fact]
    public async Task A_player_can_come_while_the_only_fleet_is_starting_again()
    {
        var only = _fleets.Now[0];
        _fleets.Remove(only);
        using var ana = await InviteAsync("Ana");

        var visiting = VisitAsync(ana);
        await Task.Delay(300);
        Assert.False(visiting.IsCompleted);
        _fleets.Add("", _server);

        await using var visit = (await visiting).Value!;
        Assert.Single(_door.Visitors);
    }

    [Fact]
    public async Task A_player_can_turn_back_at_the_list()
    {
        using var other = new SilentServer();
        _fleets.Add("Beta", other);
        using var ana = await InviteAsync("Ana");
        using var enough = new CancellationTokenSource();
        CancellationToken? hers = null;

        await Assert.ThrowsAnyAsync<OperationCanceledException>(() => VisitAsync(ana, async (_, stop) =>
        {
            hers = stop;
            await enough.CancelAsync();
            await Task.Delay(Timeout.Infinite, stop);
            return 0;
        }, enough.Token));

        Assert.True(hers!.Value.IsCancellationRequested);
        Assert.Empty(_door.Visitors);
        await using var again = (await VisitAsync(ana)).Value!;  // And the code is not lost
    }

    [Fact]
    public async Task Who_calls_again_and_again_has_one_place_at_the_list()
    {
        using var other = new SilentServer();
        _fleets.Add("Beta", other);
        var key = ProfileKey.New();
        var secret = (await _door.InviteAsync()).Secret.ToArray();
        var asked = 0;
        for (var call = 0; call < 12; ++call)
        {
            var (_, stream) = await KnockAsync(key);
            var wire = new Wire(stream);
            await wire.SendAsync(new Hello(Wire.Version, "Many Calls", null, secret, new byte[32], null), _stop.Token);
            if ((await wire.ReceiveAsync(_stop.Token)).Kind == MessageKind.Fleets)
            {
                ++asked;
            }
        }
        Assert.Equal(12, asked);  // The one before is put out each time, and never this one

        using var ana = await InviteAsync("Ana");
        await using var visit = (await VisitAsync(ana)).Value!;
        Assert.Single(_door.Visitors);
    }

    [Fact]
    public void A_few_homes_cannot_take_all_places_at_the_list()
    {
        var clock = new HandClock();
        var choosers = new Choosers(clock);
        var inside = Enumerable.Range(0, Choosers.MostFromOneHome).Select(_ => choosers.TryBegin(SaveKey.NewAccount(), Home(1), default)!).ToList();
        Assert.All(inside, Assert.NotNull);
        Assert.Null(choosers.TryBegin(SaveKey.NewAccount(), Home(1), default));  // From there no more
        for (var home = 2; inside.Count < Choosers.Most; ++home)
        {
            inside.AddRange(Enumerable.Range(0, Choosers.MostFromOneHome).Select(_ => choosers.TryBegin(SaveKey.NewAccount(), Home(home), default)!));
        }

        Assert.Null(choosers.TryBegin(SaveKey.NewAccount(), Home(99), default));  // They may think for a minute
        clock.Now += Choosers.WhenCrowded;
        using var honest = choosers.TryBegin(SaveKey.NewAccount(), Home(99), default);
        Assert.NotNull(honest);
        Assert.True(SpinWait.SpinUntil(() => inside[0].Token.IsCancellationRequested, 5000));  // Who thinks the longest goes
        Assert.False(inside[1].Token.IsCancellationRequested);

        inside.ForEach(one => one.Dispose());
        Assert.NotNull(choosers.TryBegin(SaveKey.NewAccount(), Home(1), default));

        static IPAddress Home(int number) => IPAddress.Parse($"2001:db8:0:{number}::{Random.Shared.Next(1, 9999)}");
    }

    private sealed class HandClock : TimeProvider
    {
        public DateTimeOffset Now { get; set; } = new(2026, 12, 28, 12, 0, 0, TimeSpan.Zero);

        public override DateTimeOffset GetUtcNow() => Now;
    }

    [Fact]
    public async Task Without_a_fleet_the_player_hears_it_and_nobody_chooses_for_ever()
    {
        using var nothing = new Wire(new MemoryStream());
        Assert.Null(await new FleetChoice(nothing, () => [], null) { FleetComes = TimeSpan.Zero }.AskAsync(false, _stop.Token));
        Assert.Null(await new FleetChoice(nothing, () => [new FleetInfo(1, "", 1, ["Ana"])], null).AskAsync(false, _stop.Token));

        var said = new MemoryStream();
        using (var writer = new Wire(said))
        {
            for (var i = 0; i < 60; ++i)
            {
                await writer.SendChoiceAsync(9, _stop.Token);
            }
        }
        using var wire = new Wire(new OneWay(new MemoryStream(said.ToArray())));
        var choice = new FleetChoice(wire, () => [new FleetInfo(1, "", 1, []), new FleetInfo(2, "", 1, [])], null);
        await Assert.ThrowsAnyAsync<IOException>(async () =>
        {
            while (true)
            {
                Assert.Equal(9, await choice.AskAsync(true, _stop.Token));
            }
        });
    }

    [Fact]
    public void What_a_strangers_server_calls_its_fleets_is_cleaned()
    {
        var fleets = FriendVisit.Checked([new FleetInfo(1, "Al\u202Epha\n" + new string('x', 5000), int.MaxValue, ["Ana", "<\u202E>", null!]), null!, new FleetInfo(2, null!, -5, null!)]);

        Assert.Equal(2, fleets.Count);
        Assert.StartsWith("Alphaxx", fleets[0].Name, StringComparison.Ordinal);
        Assert.Equal((ProfileName.MaxLength, ServerSize.Most), (fleets[0].Name.Length, fleets[0].Places));
        Assert.Equal(["Ana"], fleets[0].Players);
        Assert.Equal(("", 0, 0), (fleets[1].Name, fleets[1].Places, fleets[1].Players.Count));
        Assert.Empty(FriendVisit.Checked(null));
    }

    /// <summary>Reads what is there, and swallows what is written.</summary>
    private sealed class OneWay(Stream from) : Stream
    {
        public override bool CanRead => true;
        public override bool CanSeek => false;
        public override bool CanWrite => true;
        public override long Length => throw new NotSupportedException();
        public override long Position { get => throw new NotSupportedException(); set => throw new NotSupportedException(); }
        public override int Read(byte[] buffer, int offset, int count) => from.Read(buffer, offset, count);
        public override void Write(byte[] buffer, int offset, int count)
        {
        }
        public override void Flush()
        {
        }
        public override long Seek(long offset, SeekOrigin origin) => throw new NotSupportedException();
        public override void SetLength(long value) => throw new NotSupportedException();
    }
}
