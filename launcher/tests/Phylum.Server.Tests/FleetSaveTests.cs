using System.Buffers.Binary;
using System.Net.Sockets;
using System.Reflection;
using System.Text;
using System.Text.Json;
using System.Xml.Linq;
using Microsoft.Extensions.Logging.Abstractions;
using Phylum.Fleets;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Server.Tests;

/// <summary>Whose progress lies where, while players are in a fleet, and what the door takes from one that lies.</summary>
public sealed class FleetSaveTests : IAsyncLifetime, IDisposable
{
    private readonly string _folder = Directory.CreateTempSubdirectory("phylum-saves-").FullName;
    private readonly CancellationTokenSource _stop = new(TimeSpan.FromSeconds(30));
    private readonly List<IDisposable> _open = [];
    private readonly Shelter _door;
    private readonly SaveKey _ana = SaveKey.NewAccount();
    private FleetHarbour _harbour = null!;

    public FleetSaveTests() => _open.Add(_door = new Shelter(Path.Combine(_folder, "door")));

    private string Place => Path.Combine(_folder, "door.sock");

    public Task InitializeAsync()
    {
        _harbour = new FleetHarbour(Place, new FleetNames([]), new ServerSize(5), new ServerRules(), _door.Vault, NullLogger<FleetHarbour>.Instance);
        _harbour.Open();
        return Task.CompletedTask;
    }

    public async Task DisposeAsync()
    {
        await _harbour.DisposeAsync();
        _open.ForEach(one => one.Dispose());
        Directory.Delete(_folder, recursive: true);
    }

    public void Dispose() => _stop.Dispose();

    private static Player PlayerOf(SaveKey save, string name = "Ana") => new(save, ProfileName.TryCreate(name, out var valid) ? valid : null!, null);

    private async Task<(FleetSession Session, Shelter Fleet, FleetTests.GameOfATest Game, Task<bool> Running)> FleetAsync(string name, bool isSlow = false)
    {
        var (fleet, game) = (new Shelter(Path.Combine(_folder, name)), new FleetTests.GameOfATest());
        _open.AddRange([fleet, game]);
        var running = new FleetShip(Place, (_, _, _) => Task.FromResult<FleetGame?>(new FleetGame(game, isSlow ? SlowDisk.Of(fleet.Saves) : fleet.Saves, fleet.Pictures)), NullLogger.Instance) { NewsEvery = TimeSpan.FromMilliseconds(100) }.RunAsync(default);
        return ((FleetSession)(await _harbour.StartAsync(_stop.Token)).Value!, fleet, game, running);
    }

    private async Task UntilAsync(Func<bool> isSo)
    {
        while (!isSo())
        {
            await Task.Delay(20, _stop.Token);
        }
    }

    [Fact]
    public async Task A_player_gets_their_progress_and_the_door_has_it_back_while_they_play_and_at_the_end()
    {
        var (old, edited) = (Shelter.Look(4, 1), Shelter.Look(4, 2));
        _door.Write(_ana, dna: 100, look: old);
        _door.Write(SaveKey.NewAccount(), "Ben", id: 78);
        var (session, fleet, game, _) = await FleetAsync("One");
        await using var ending = session;

        await session.AdmitAsync(PlayerOf(_ana), SignInTicket.New());

        Assert.Equal("100", fleet.Read(_ana));  // Before the game server lets them in
        Assert.True(File.Exists(fleet.PictureOf(old, "large")) && File.Exists(fleet.PictureOf(old, "thumb")));
        Assert.Single(Directory.GetFiles(fleet.Folders.Saves));  // Nobody else's
        Assert.StartsWith("admit", game.Heard.First(), StringComparison.Ordinal);

        fleet.Write(_ana, dna: 150, look: edited);
        await UntilAsync(() => _door.Read(_ana) == "150");
        Assert.True(File.Exists(_door.PictureOf(edited, "large")));

        game.Saving = save => fleet.Write(save!, dna: 175, look: edited);
        Assert.True(await session.ReleaseAsync(_ana, _stop.Token));

        Assert.Equal(("175", null), (_door.Read(_ana), fleet.Read(_ana)));  // Here, and no longer there
        Assert.Equal([100], (await _door.Vault.EarlierAsync(_ana, default)).Select(one => one.Contents.Dna));
        Assert.Empty(_door.Log.All);

        await session.AdmitAsync(PlayerOf(_ana), SignInTicket.New());
        Assert.Equal("175", fleet.Read(_ana));
    }

    [Fact]
    public async Task Nobody_is_let_in_before_all_of_a_large_save_has_arrived()
    {
        var looks = Enumerable.Range(1, 80).Select(hero => Shelter.Look((uint)hero, (byte)hero)).ToList();
        looks.ForEach(look => _door.Write(_ana, look: look));
        var save = XElement.Load(_door.PathOf(_ana));
        save.Element("creatures")!.ReplaceNodes(looks.Select(look => new XElement("creature", new XElement("id", look.Hero), new XElement("version", look.Number))));
        save.Save(_door.PathOf(_ana));
        var (session, fleet, _, _) = await FleetAsync("One", isSlow: true);
        await using var ending = session;

        await session.AdmitAsync(PlayerOf(_ana), SignInTicket.New());

        Assert.Equal("100", fleet.Read(_ana));
        Assert.Equal(160, Directory.GetFiles(fleet.Folders.HeroPictures, "*.png").Length);
        Assert.Equal(XElement.Load(_door.PathOf(_ana)).ToString(), XElement.Load(fleet.PathOf(_ana)).ToString());
    }

    [Fact]
    public async Task Who_is_still_there_is_let_in_again_without_a_step_back()
    {
        _door.Write(_ana, dna: 100);
        var (session, fleet, _, _) = await FleetAsync("One");
        await using var ending = session;
        await session.AdmitAsync(PlayerOf(_ana), SignInTicket.New());
        fleet.Write(_ana, dna: 150);

        await session.AdmitAsync(PlayerOf(_ana), SignInTicket.New());  // The line broke, and they are back at once

        Assert.Equal("150", fleet.Read(_ana));
    }

    [Fact]
    public async Task A_new_player_begins_there_and_never_with_the_number_of_another()
    {
        _door.Write(SaveKey.NewAccount(), "Ben", id: 78);
        var (session, fleet, game, _) = await FleetAsync("One");
        await using var ending = session;
        fleet.Write(_ana, dna: 999_999);  // Left from another life

        await session.AdmitAsync(PlayerOf(_ana), SignInTicket.New());
        Assert.Null(fleet.Read(_ana));

        game.Saving = save => fleet.Write(save!, "Somebody else", dna: 100, id: 78);
        await session.ReleaseAsync(_ana, _stop.Token);

        Assert.Equal("100", _door.Read(_ana));
        var number = _door.Read(_ana, "id");
        Assert.True(int.Parse(number!, null) > 0 && number != "78");
        Assert.Equal("Ana", XElement.Load(_door.PathOf(_ana)).Element("name")!.Value);
        await session.AdmitAsync(PlayerOf(_ana), SignInTicket.New());
        game.Saving = save => fleet.Write(save!, dna: 120, id: 5);
        await session.ReleaseAsync(_ana, _stop.Token);
        Assert.Equal(("120", number), (_door.Read(_ana), _door.Read(_ana, "id")));  // And keeps it
    }

    [Fact]
    public async Task What_nobody_can_win_is_refused_and_the_old_save_stays()
    {
        _door.Write(_ana, dna: 100);
        var (session, fleet, game, _) = await FleetAsync("One");
        await using var ending = session;
        await session.AdmitAsync(PlayerOf(_ana), SignInTicket.New());

        fleet.Write(_ana, dna: 1_000_100);
        await UntilAsync(() => _door.Log.All.Count > 0);
        fleet.Write(_ana, dna: 1_000_200);
        game.Saving = save => fleet.Write(save!, dna: 1_000_300);
        await session.ReleaseAsync(_ana, _stop.Token);

        Assert.Equal("100", _door.Read(_ana));
        Assert.Contains("DNA from 100 to 1000100", Assert.Single(_door.Log.All), StringComparison.Ordinal);  // Once, and not every 20 seconds
        Assert.Equal("1000300", XElement.Load(Path.Combine(_door.Folders.Data, SaveVault.Refused, _ana.Value + ".xml")).Element("account")!.Element("dna")!.Value);
    }

    [Fact]
    public async Task When_a_fleet_crashes_the_door_has_what_was_saved_last_and_another_fleet_gets_it()
    {
        _door.Write(_ana, dna: 100);
        var (session, fleet, game, running) = await FleetAsync("One");
        await session.AdmitAsync(PlayerOf(_ana), SignInTicket.New());

        fleet.Write(_ana, dna: 130);
        game.Crash();
        Assert.False(await running);
        await session.Ended.WaitAsync(_stop.Token);
        await session.DisposeAsync();

        Assert.Equal("130", _door.Read(_ana));
        var (next, other, _, _) = await FleetAsync("Two");
        await using var ending = next;
        await next.AdmitAsync(PlayerOf(_ana), SignInTicket.New());
        Assert.Equal("130", other.Read(_ana));
    }

    [Fact]
    public async Task When_the_door_stops_it_has_everything_first()
    {
        _door.Write(_ana, dna: 100);
        var (session, fleet, game, running) = await FleetAsync("One");
        await session.AdmitAsync(PlayerOf(_ana), SignInTicket.New());
        game.Saving = _ => fleet.Write(_ana, dna: 160);

        Assert.True(await session.StopAsync());

        Assert.Equal("160", _door.Read(_ana));
        await session.DisposeAsync();
        Assert.True(await running);
    }

    [Fact]
    public async Task Nobody_is_in_two_fleets_at_once()
    {
        _door.Write(_ana, dna: 100);
        var (one, first, game, _) = await FleetAsync("One");
        await using var endingOne = one;
        var (two, second, _, _) = await FleetAsync("Two");
        await using var endingTwo = two;
        await one.AdmitAsync(PlayerOf(_ana), SignInTicket.New());
        game.Saving = save => first.Write(save ?? _ana, dna: 140);

        game.LetsGo = false;
        await Assert.ThrowsAsync<IOException>(() => two.AdmitAsync(PlayerOf(_ana), SignInTicket.New()));
        Assert.Null(second.Read(_ana));

        game.LetsGo = true;
        await two.AdmitAsync(PlayerOf(_ana), SignInTicket.New());
        Assert.Equal((null, "140"), (first.Read(_ana), second.Read(_ana)));
    }

    [Fact]
    public async Task A_damaged_save_keeps_the_player_out_and_is_not_written_over()
    {
        _door.Write(_ana);
        await File.WriteAllTextAsync(_door.PathOf(_ana), "<user><na");
        var (session, _, game, _) = await FleetAsync("One");
        await using var ending = session;

        await Assert.ThrowsAsync<IOException>(() => session.AdmitAsync(PlayerOf(_ana), SignInTicket.New()));

        Assert.Empty(game.Heard);
        Assert.Equal("<user><na", await File.ReadAllTextAsync(_door.PathOf(_ana)));
    }

    [Fact]
    public async Task A_fleet_that_lies_changes_nothing_but_the_saves_of_its_own_players()
    {
        var (bens, cleos, theirs) = (SaveKey.NewAccount(), SaveKey.NewAccount(), Shelter.Look(4, 9));
        _door.Write(cleos, "Cleo", dna: 300, id: 79);
        _door.Write(_ana, dna: 100);
        _door.Write(bens, "Ben", dna: 500, id: 78, look: theirs);
        await File.WriteAllTextAsync(_door.PictureOf(theirs, "large"), "Ben's");
        var (good, _, _, _) = await FleetAsync("Good");
        await using var ending = good;
        await good.AdmitAsync(PlayerOf(cleos, "Cleo"), SignInTicket.New());
        await using var evil = new FleetWire(await KnockAsync());
        evil.Send(FleetMessage.Hello, new FleetHello(FleetWire.Version), FleetJson.Default.FleetHello);
        await evil.ReceiveAsync(_stop.Token);
        evil.Send(FleetMessage.Ready, new FleetReady(8081, 42127, 3660, [8081], [3659]), FleetJson.Default.FleetReady);
        var session = (FleetSession)(await _harbour.StartAsync(_stop.Token)).Value!;
        var obeying = Task.Run(async () =>
        {
            try
            {
                while (true)
                {
                    var (kind, content) = await evil.ReceiveAsync(_stop.Token);
                    if (kind == FleetMessage.Order)
                    {
                        evil.Send(FleetMessage.Done, new FleetDone(JsonSerializer.Deserialize(content, FleetJson.Default.FleetOrder)!.Id, true), FleetJson.Default.FleetDone);
                    }
                }
            }
            catch (IOException)
            {
                // The door has hung up
            }
        });
        await session.AdmitAsync(PlayerOf(_ana), SignInTicket.New());

        evil.SendSave(bens, Bytes("<user><name>Ben</name><account><dna>0</dna></account></user>"));  // He does not play at all
        evil.SendSave(cleos, Bytes("<user><name>Cleo</name><account><dna>0</dna></account></user>"));  // And she plays in the other fleet
        evil.SendLook(bens, Shelter.Look(7, 1));
        evil.SendSave(_ana, Bytes("no save at all"));
        evil.SendSave(_ana, Bytes("""<!DOCTYPE user [<!ENTITY x SYSTEM "file:///etc/passwd">]><user><name>&x;</name><account/></user>"""));
        evil.SendSave(_ana, []);
        evil.SendLook(_ana, theirs);  // Ben's picture is there already, and stays his
        evil.SendLook(_ana, Shelter.Look(8, 3));  // No hero of hers has it
        evil.SendSave(_ana, Bytes($"<user><name>Ben</name><password>x</password><account><id>78</id><dna>110</dna></account><creatures><creature><id>4</id><version>{theirs.Number}</version></creature><creature><id>5</id><version>12345</version></creature></creatures></user>"));
        Assert.True(await session.ReleaseAsync(_ana, _stop.Token));

        Assert.Equal(("500", "300"), (_door.Read(bens), _door.Read(cleos)));
        Assert.Equal(("110", "77"), (_door.Read(_ana), _door.Read(_ana, "id")));
        var hers = XElement.Load(_door.PathOf(_ana));
        Assert.Equal(("Ana", ""), (hers.Element("name")!.Value, hers.Element("password")!.Value));
        Assert.Equal([$"{theirs.Number}", "1"], hers.Descendants("version").Select(version => version.Value));  // Without pictures the game would hang
        Assert.Equal("Ben's", await File.ReadAllTextAsync(_door.PictureOf(theirs, "large")));
        Assert.Equal(2, Directory.GetFiles(_door.Folders.HeroPictures).Length);
        evil.SendSave(_ana, Bytes("<user><name>Ana</name><account><dna>120</dna></account></user>"));  // She has left
        session.Kill();
        await session.DisposeAsync();
        await obeying;
        Assert.Equal("110", _door.Read(_ana));
    }

    [Theory]
    [InlineData((byte)7, 9 * 1024 * 1024)]
    [InlineData((byte)8, 700 * 1024)]
    public async Task A_fleet_cannot_send_more_than_a_save_or_a_look_can_have(byte kind, int length)
    {
        using var odd = await KnockAsync();
        var head = new byte[5];
        BinaryPrimitives.WriteInt32BigEndian(head, length);
        head[4] = kind;
        await odd.SendAsync(head, _stop.Token);

        Assert.Equal(0, await odd.ReceiveAsync(new byte[1], _stop.Token));
    }

    [Fact]
    public async Task The_host_can_give_somebody_back_what_they_had()
    {
        _door.Write(_ana, dna: 100);
        var (session, fleet, game, _) = await FleetAsync("One");
        await using var ending = session;
        await session.AdmitAsync(PlayerOf(_ana), SignInTicket.New());
        game.Saving = save => fleet.Write(save ?? _ana, dna: 0, level: 1);
        fleet.Write(_ana, dna: 3);

        var before = Assert.Single(await _door.Vault.EarlierAsync(_ana, default));
        game.LetsGo = false;
        Assert.False(await _door.Vault.RestoreAsync(_ana, before.Taken, default));  // They still play
        game.LetsGo = true;
        Assert.True(await _door.Vault.RestoreAsync(_ana, before.Taken, default));

        Assert.Equal("100", _door.Read(_ana));
        Assert.Equal([0, 100], (await _door.Vault.EarlierAsync(_ana, default)).Select(one => one.Contents.Dna));  // And what they had until now is not lost
        await session.AdmitAsync(PlayerOf(_ana), SignInTicket.New());
        Assert.Equal("100", fleet.Read(_ana));
    }

    [Fact]
    public void Only_what_is_absurd_is_refused()
    {
        var clock = new Clock();
        var (check, had) = (new SaveCheck(clock), Save(dna: 5_000_000));

        // A whole bag sold, bought back and sold again, many times within a minute
        for (var i = 0; i < 20; ++i)
        {
            Assert.Null(check.Look(_ana, Save(dna: 5_115_000), had).Absurd);
            Assert.Null(check.Look(_ana, had, Save(dna: 5_115_000)).Absurd);
        }
        // Hours of play at the end of the game, each mission at once
        for (var (i, dna) = (0, 5_000_000L); i < 100; ++i, dna += 50_000)
        {
            clock.Now += TimeSpan.FromMinutes(5);
            Assert.Equal((null, null), check.Look(_ana, Save(dna + 50_000), Save(dna)));
        }
        Assert.Null(check.Look(_ana, Save(dna: 0), Save(dna: 20_000_000)).Absurd);  // The dearest thing in the shop

        // What was there before is not this fleet's doing, such as an account that a test has made
        Assert.Null(check.Look(_ana, Save(dna: 100, room: 2500, levels: -1), Save(dna: 90, room: 2500, levels: -1)).Absurd);

        Assert.NotNull(check.Look(_ana, Save(dna: 1_000_100), Save(dna: 100)).Absurd);
        Assert.NotNull(check.Look(_ana, Save(dna: 100, room: 2500), Save(dna: 100)).Absurd);
        Assert.NotNull(check.Look(_ana, Save(dna: 100, levels: -1), Save(dna: 100)).Absurd);
        Assert.NotNull(check.Look(_ana, Save(dna: 100, levels: 40), Save(dna: 100)).Absurd);
        Assert.NotNull(check.Look(SaveKey.NewAccount(), Save(dna: 10_000_000), null).Absurd);  // A first save is one as well
    }

    [Fact]
    public void Coming_again_and_again_does_not_make_the_limit_larger_and_the_host_hears_of_it_before()
    {
        var clock = new Clock();
        var check = new SaveCheck(clock);

        Assert.Equal((null, null), check.Look(_ana, Save(dna: 100_000), Save(dna: 0)));
        Assert.Equal((null, "DNA from 100000 to 200000"), check.Look(_ana, Save(dna: 200_000), Save(dna: 100_000)));
        clock.Now += TimeSpan.FromMinutes(1);
        Assert.Equal("DNA from 200000 to 300000", check.Look(_ana, Save(dna: 300_000), Save(dna: 200_000)).Absurd);
        clock.Now += TimeSpan.FromMinutes(5);
        Assert.Null(check.Look(_ana, Save(dna: 300_000), Save(dna: 200_000)).Absurd);
        clock.Now -= TimeSpan.FromDays(1);  // Set back
        Assert.Null(check.Look(_ana, Save(dna: 300_001), Save(dna: 300_000)).Absurd);
    }

    private static XElement Save(long dna, int room = 180, int levels = 0) =>
        new("user", new XElement("account", new XElement("dna", dna), new XElement("unlock_inventory", room), new XElement("chain_progression", levels)));

    private static byte[] Bytes(string text) => Encoding.UTF8.GetBytes(text);

    private async Task<Socket> KnockAsync()
    {
        var socket = new Socket(AddressFamily.Unix, SocketType.Stream, ProtocolType.Unspecified);
        await socket.ConnectAsync(new UnixDomainSocketEndPoint(Place), _stop.Token);
        await socket.SendAsync(new[] { FleetWire.Talk }, _stop.Token);
        return socket;
    }

    /// <summary>Takes its time for a save, as a computer does that has much to do.</summary>
#pragma warning disable CA1852  // The proxy is a class made from this one
    internal class SlowDisk : DispatchProxy
#pragma warning restore CA1852
    {
        private ISaveStore _real = null!;

        public static ISaveStore Of(ISaveStore real)
        {
            var slow = Create<ISaveStore, SlowDisk>();
            ((SlowDisk)(object)slow)._real = real;
            return slow;
        }

        protected override object? Invoke(MethodInfo? targetMethod, object?[]? args)
        {
            return targetMethod!.Name == nameof(ISaveStore.WriteAsync) ? LaterAsync() : targetMethod.Invoke(_real, args);

            async Task LaterAsync()
            {
                await Task.Delay(300);
                await (Task)targetMethod.Invoke(_real, args)!;
            }
        }
    }

    private sealed class Clock : TimeProvider
    {
        public DateTimeOffset Now { get; set; } = new(2026, 12, 28, 12, 0, 0, TimeSpan.Zero);

        public override DateTimeOffset GetUtcNow() => Now;
    }
}
