using System.Buffers.Binary;
using System.Collections.Concurrent;
using System.Net;
using System.Net.Sockets;
using System.Text;
using Microsoft.Extensions.Logging;
using Microsoft.Extensions.Logging.Abstractions;
using Phylum.Fleets;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Launcher.Infrastructure.Friends;
using Phylum.Launcher.Quic;

namespace Phylum.Server.Tests;

/// <summary>The door and a fleet, with the socket in a file between them and a stand-in for the game server behind the fleet.</summary>
public sealed class FleetTests : IAsyncLifetime, IDisposable
{
    private static readonly IPAddress Guest = IPAddress.Parse("127.0.0.7");

    private readonly string _folder = Directory.CreateTempSubdirectory("phylum-fleet-").FullName;
    private readonly CancellationTokenSource _stop = new(TimeSpan.FromSeconds(30));
    private readonly GameOfATest _game = new();
    private readonly ConcurrentBag<GameOfATest> _others = [];
    private readonly ServerRules _rules = new() { AreHeroCostsChecked = true, HeroEditsPerHour = 7, Chat = new ChatRules { BlockedWords = ["darn"], Lobby = false }, Game = new Dictionary<string, string> { ["Dna"] = "2", ["Pvp"] = "false" } };
    private readonly Dictionary<int, IReadOnlyDictionary<string, string>> _own = new() { [0] = new Dictionary<string, string> { ["EnemyHealth"] = "3", ["Pvp"] = "true" }, [1] = new Dictionary<string, string> { ["Orbs"] = "9" } };
    private readonly Shelter _door, _fleet;
    private FleetHarbour _harbour = null!;

    public FleetTests() => (_door, _fleet) = (new Shelter(Path.Combine(_folder, "door")), new Shelter(Path.Combine(_folder, "fleet")));

    private string Place => FleetHarbour.PlaceOf(_folder, 0);

    public Task InitializeAsync()
    {
        _harbour = new FleetHarbour(_folder, new FleetNames(["One"]), new ServerSize(5), new FleetRules(_rules, _own), _door.Vault, NullLogger<FleetHarbour>.Instance);
        _harbour.Open();
        return Task.CompletedTask;
    }

    public async Task DisposeAsync()
    {
        await _harbour.DisposeAsync();
        Directory.Delete(_folder, recursive: true);
    }

    public void Dispose()
    {
        _game.Dispose();
        foreach (var other in _others)
        {
            other.Dispose();
        }
        _door.Dispose();
        _fleet.Dispose();
        _stop.Dispose();
    }

    private Task<bool> StartFleet(int number = 0, CancellationToken stop = default) => new FleetShip(FleetHarbour.PlaceOf(_folder, number), (size, rules, _) =>
    {
        var game = number == 0 ? _game : new GameOfATest();
        (game.Size, game.Rules) = (size, rules);
        _others.Add(game);
        return Task.FromResult<FleetGame?>(new FleetGame(game, _fleet.Saves, _fleet.Pictures));
    }, NullLogger.Instance).RunAsync(stop);

    private async Task<FleetSession> NextAsync() => (FleetSession)(await _harbour.StartAsync(_stop.Token)).Value!;

    [Fact]
    public async Task The_fleet_starts_as_the_hosts_settings_say_and_obeys()
    {
        var fleet = StartFleet();
        await using var session = await NextAsync();

        Assert.Equal(("One", 5, 7), (session.Name, _game.Size!.Guests, _game.Rules!.HeroEditsPerHour));
        Assert.Equal((true, false, "darn"), (_game.Rules.AreHeroCostsChecked, _game.Rules.Chat!.Lobby, _game.Rules.Chat.BlockedWords[0]));
        Assert.Equal(new Dictionary<string, string> { ["Dna"] = "2", ["EnemyHealth"] = "3" }, _game.Rules.Game);  // The server's, and what is this fleet's own
        await session.SayAsync("Back in five minutes");
        Assert.Equal("Back in five minutes", Assert.Single(_game.Said));
        Assert.Equal((_game.Ports.Web, _game.Ports.Quality), (session.Ports.Web, session.Ports.Quality));
        Assert.Equal(_game.Ports.Levels, session.Ports.Levels);
        Assert.True(await session.AnswersAsync(_stop.Token));

        var (save, ticket) = (SaveKey.NewAccount(), SignInTicket.New());
        ProfileName.TryCreate("Silver Gecko", out var name);
        await session.AdmitAsync(new Player(save, name!, ProfilePicture.All[4], ShowsNewItems: true), ticket);
        await session.MuteAsync(save, TimeSpan.FromMinutes(3));
        await session.MuteAsync(save, null);
        Assert.True(await session.ReleaseAsync(save, _stop.Token));
        _game.LetsGo = false;
        Assert.False(await session.ReleaseAsync(save, _stop.Token));

        Assert.Equal([$"admit {save} Silver Gecko 4 with new items {ticket.Value}", $"mute {save} 180", $"mute {save} ", $"release {save}", $"release {save}"], _game.Heard);
        Assert.True(await session.StopAsync());
        Assert.True(await fleet);
    }

    [Fact]
    public async Task A_guests_connections_and_packets_reach_the_game_server_from_their_own_address()
    {
        _ = StartFleet();
        await using var session = await NextAsync();
        await using var line = session.OpenLine(Guest);

        using var near = await line.ConnectAsync(_game.Ports.Web, _stop.Token);
        using var server = await _game.Web.AcceptSocketAsync(_stop.Token);
        Assert.Equal(Guest, ((IPEndPoint)server.RemoteEndPoint!).Address);
        await near.SendAsync("hello"u8.ToArray(), _stop.Token);
        near.Shutdown(SocketShutdown.Send);
        Assert.Equal("hello", await ReadAllAsync(server));
        await server.SendAsync(new byte[300_000], _stop.Token);  // One side has ended, the other goes on
        server.Shutdown(SocketShutdown.Send);
        Assert.Equal(300_000, (await ReadAllAsync(near)).Length);

        var answer = new TaskCompletionSource<string>();
        line.Received = (port, flow, packet) => answer.TrySetResult($"{port} {flow} {Encoding.ASCII.GetString(packet)}");
        line.Send(1, 9, "ping"u8);
        var came = await _game.Level.ReceiveAsync(_stop.Token);
        Assert.Equal((Guest, "ping"), (came.RemoteEndPoint.Address, Encoding.ASCII.GetString(came.Buffer)));
        await _game.Level.SendAsync("pong"u8.ToArray(), came.RemoteEndPoint, _stop.Token);
        Assert.Equal("1 9 pong", await answer.Task.WaitAsync(_stop.Token));
    }

    [Fact]
    public async Task A_players_launcher_reaches_the_game_server_through_the_door()
    {
        _ = StartFleet();
        await using var session = await NextAsync();
        PeerIdentity host = new(ProfileKey.New().ToArray()), guest = new(ProfileKey.New().ToArray());
        await using var listener = QuicLinkListener.Open(host, new IPEndPoint(IPAddress.Loopback, 0));
        var connecting = QuicLink.ConnectAsync(guest, new IPEndPoint(IPAddress.Loopback, listener.Port), null, _stop.Token);
        await using var there = await listener.AcceptAsync(_stop.Token);
        await using var here = (await connecting)!;
        there.AllowStreams(8);
        await using var relay = new HostRelay(there, session.Ports, session.OpenLine(Guest));

        await using var stream = await here.OpenStreamAsync(_stop.Token);
        var port = new byte[2];
        BinaryPrimitives.WriteUInt16BigEndian(port, (ushort)session.Ports.Web);
        await stream.WriteAsync((byte[])[.. port, .. "GET /"u8], _stop.Token);
        using var server = await _game.Web.AcceptSocketAsync(_stop.Token);
        var asked = new byte[5];
        await server.ReceiveAsync(asked, _stop.Token);
        await server.SendAsync("page"u8.ToArray(), _stop.Token);
        var page = new byte[4];
        await stream.ReadExactlyAsync(page, _stop.Token);

        Assert.Equal(("GET /", "page", Guest), (Encoding.ASCII.GetString(asked), Encoding.ASCII.GetString(page), ((IPEndPoint)server.RemoteEndPoint!).Address));
    }

    [Fact]
    public async Task Many_connections_at_once_do_not_get_mixed_up()
    {
        _ = StartFleet();
        await using var session = await NextAsync();
        await using var line = session.OpenLine(Guest);
        var serving = Task.Run(async () =>
        {
            for (var i = 0; i < 40; ++i)
            {
                var one = await _game.Web.AcceptSocketAsync(_stop.Token);
                _ = Task.Run(async () =>
                {
                    using (one)
                    {
                        await one.SendAsync(Encoding.ASCII.GetBytes("you said " + await ReadAllAsync(one)), _stop.Token);
                    }
                });
            }
        });

        var said = await Task.WhenAll(Enumerable.Range(0, 40).Select(async i =>
        {
            using var near = await line.ConnectAsync(_game.Ports.Web, _stop.Token);
            await near.SendAsync(Encoding.ASCII.GetBytes($"{i}"), _stop.Token);
            near.Shutdown(SocketShutdown.Send);
            return await ReadAllAsync(near);
        }));

        await serving;
        Assert.Equal(Enumerable.Range(0, 40).Select(i => $"you said {i}"), said);
    }

    [Fact]
    public async Task Nothing_but_the_game_servers_own_ports_can_be_reached()
    {
        using var other = new TcpListener(IPAddress.Loopback, 0);
        other.Start();
        _ = StartFleet();
        await using var session = await NextAsync();
        await using var line = session.OpenLine(Guest);

        await Assert.ThrowsAsync<IOException>(() => line.ConnectAsync(((IPEndPoint)other.LocalEndpoint).Port, _stop.Token));
        Assert.False(other.Pending());
        Assert.True(await session.AnswersAsync(_stop.Token));
    }

    [Fact]
    public async Task Nobody_can_come_to_the_game_server_as_its_host()
    {
        var fleet = StartFleet();
        await using var session = await NextAsync();

        session.OpenLine(IPAddress.Loopback);  // From there it takes orders that no guest may give

        await session.Ended.WaitAsync(_stop.Token);
        await fleet;
        Assert.Empty(_game.Lines);
    }

    [Fact]
    public async Task When_the_game_server_crashes_the_fleet_ends_and_the_door_knows()
    {
        var fleet = StartFleet();
        await using var session = await NextAsync();
        await using var line = session.OpenLine(Guest);

        _game.Crash();

        Assert.False(await fleet);
        await session.Ended.WaitAsync(_stop.Token);
        Assert.False(await session.AnswersAsync(_stop.Token));
        Assert.False(await session.ReleaseAsync(SaveKey.NewAccount(), _stop.Token));
        await Assert.ThrowsAsync<IOException>(() => line.ConnectAsync(_game.Ports.Web, _stop.Token));
    }

    [Fact]
    public async Task When_the_door_is_gone_the_fleet_saves_and_ends()
    {
        var fleet = StartFleet();
        var session = await NextAsync();

        session.Kill();
        await session.DisposeAsync();

        Assert.True(await fleet);
        Assert.True(_game.IsStopped);
    }

    [Fact]
    public async Task Fleets_are_called_as_the_host_says_and_one_that_comes_back_has_its_name_again()
    {
        var first = StartFleet();
        var one = await NextAsync();
        _ = StartFleet(number: 1);
        await using var two = await NextAsync();
        Assert.Equal(("One", "Fleet 2"), (one.Name, two.Name));

        one.Kill();
        await one.DisposeAsync();
        await first;
        _ = StartFleet();
        await using var again = await NextAsync();

        Assert.Equal("One", again.Name);
        var running = new RunningFleets();
        running.Add(two.Name, two);
        running.Add(again.Name, again);
        Assert.Equal(["One", "Fleet 2"], running.Now.Select(fleet => fleet.Name));  // Where players are used to find it
    }

    [Fact]
    public async Task What_the_game_server_wants_the_host_to_know_reaches_the_doors_log()
    {
        var log = Path.Combine(_folder, "notices.txt");
        await File.WriteAllTextAsync(log, "\n");
        var told = new Shelter.Lines();
        await _harbour.DisposeAsync();
        _harbour = new FleetHarbour(_folder, new FleetNames(["One"]), new ServerSize(5), new FleetRules(_rules, _own), _door.Vault, new Logger<FleetHarbour>(new OneLog(told)));
        _harbour.Open();
        _ = new FleetShip(Place, (_, _, _) => Task.FromResult<FleetGame?>(new FleetGame(_game, _fleet.Saves, _fleet.Pictures)), NullLogger.Instance) { NewsEvery = TimeSpan.FromMilliseconds(100), Notices = log }.RunAsync(default);
        await using var session = await NextAsync();

        await File.AppendAllTextAsync(log, "Ana jumped 3 times, 80 steps at most\n\n");
        while (told.All.Count == 0)
        {
            await Task.Delay(20, _stop.Token);
        }
        await File.WriteAllTextAsync(log, "Ben \u001b[31mjumped\n");  // Started anew
        while (told.All.Count == 1)
        {
            await Task.Delay(20, _stop.Token);
        }
        await File.AppendAllTextAsync(log, new string('x', 500) + "\n" + string.Concat(Enumerable.Repeat("again\n", 500)));
        await Task.Delay(300);
        Assert.Equal(["Warning: In the fleet \"One\": Ana jumped 3 times, 80 steps at most", "Warning: In the fleet \"One\": Ben [31mjumped"], told.All.Take(2));
        Assert.InRange(told.All.Count, 3, 20);
    }

    private sealed class OneLog(Shelter.Lines lines) : ILoggerFactory
    {
        public void AddProvider(ILoggerProvider provider)
        {
        }

        public ILogger CreateLogger(string categoryName) => lines;

        public void Dispose()
        {
        }
    }

    [Fact]
    public void A_folder_can_be_made_of_two_that_cannot_be_changed()
    {
        string programs = Path.Combine(_folder, "programs"), game = Path.Combine(_folder, "game"), made = Path.Combine(_folder, "made");
        foreach (var file in new[] { Path.Combine(programs, "heroes.json"), Path.Combine(programs, "www", "static", "web", "a"), Path.Combine(game, "www", "static", "pictures", "b"), Path.Combine(game, "serverdata", "c") })
        {
            Directory.CreateDirectory(Path.GetDirectoryName(file)!);
            File.WriteAllText(file, file);
        }

        LinkedFolder.Make(made, programs, game);
        LinkedFolder.Make(made, programs, game);  // At the next start it is there already

        foreach (var file in new[] { "heroes.json", "www/static/web/a", "www/static/pictures/b", "serverdata/c" })
        {
            Assert.EndsWith(file, File.ReadAllText(Path.Combine(made, file)), StringComparison.Ordinal);
        }
    }

    [Fact]
    public async Task A_fleet_cannot_pose_as_another_even_while_that_one_starts_again()
    {
        _ = StartFleet();
        await using var one = await NextAsync();
        _ = StartFleet(number: 1);
        var two = await NextAsync();
        two.Kill();
        await two.DisposeAsync();

        using var posing = await KnockAsync();  // By the first, which reaches nothing but its own place
        await posing.SendAsync(Message(1, Encoding.UTF8.GetBytes($$"""{"version":{{FleetWire.Version}}}""")), _stop.Token);
        var isTold = false;
        _ = Task.Run(async () => isTold = await posing.ReceiveAsync(new byte[1], _stop.Token) > 0);
        _ = StartFleet(number: 1);
        await using var back = await NextAsync();

        Assert.Equal(("Fleet 2", 1), (back.Name, back.Place));
        Assert.True(await one.AnswersAsync(_stop.Token));
        Assert.False(isTold);  // How to start
    }

    [Fact]
    public async Task Whoever_has_not_said_who_they_are_gets_no_memory_and_no_many_lines()
    {
        using var large = await KnockAsync();
        var head = new byte[5];
        BinaryPrimitives.WriteInt32BigEndian(head, FleetWire.LargestSave);
        head[4] = (byte)FleetMessage.Save;  // One that has said hello may send as much
        await large.SendAsync(head, _stop.Token);
        Assert.True(await IsHungUpOnAsync(large));

        var waiting = new List<Socket>();
        for (var i = 0; i < 40; ++i)
        {
            waiting.Add(await KnockAsync());
        }
        Assert.True(await IsHungUpOnAsync(waiting[^1]).WaitAsync(TimeSpan.FromSeconds(3)));  // Not only after ten seconds
        waiting.ForEach(one => one.Dispose());
        _ = StartFleet(number: 1);  // The others do not suffer from it
        await using var other = await NextAsync();
        Assert.Equal("Fleet 2", other.Name);
    }

    [Fact]
    public async Task The_harbour_can_be_closed_twice()
    {
        var fleet = StartFleet();
        await (await NextAsync()).DisposeAsync();
        await fleet;

        await _harbour.DisposeAsync();
        await _harbour.DisposeAsync();  // The program knows it under two names, and closes both

        Assert.False(File.Exists(Place));
    }

    [Fact]
    public async Task The_fleet_waits_for_a_door_that_is_not_there_yet()
    {
        await _harbour.DisposeAsync();
        var fleet = StartFleet(stop: _stop.Token);
        await Task.Delay(300);
        Assert.False(fleet.IsCompleted);

        await InitializeAsync();
        await using var session = await NextAsync();
        Assert.True(await session.AnswersAsync(_stop.Token));
    }

    [Theory]
    [InlineData(2, """{"version":99}""")]  // Not even a hello
    [InlineData(1, """{"version":99}""")]
    [InlineData(1, "nonsense")]
    [InlineData(1, "null")]
    public async Task A_fleet_that_says_what_cannot_be_is_left_and_the_next_one_is_taken(byte kind, string text)
    {
        using var odd = await KnockAsync();
        await odd.SendAsync(Message(kind, Encoding.UTF8.GetBytes(text)), _stop.Token);
        Assert.True(await IsHungUpOnAsync(odd));

        _ = StartFleet();
        await using var session = await NextAsync();
        Assert.True(await session.AnswersAsync(_stop.Token));
    }

    [Fact]
    public async Task A_fleet_cannot_make_the_door_set_aside_much_memory_or_name_ports_that_are_none()
    {
        using var large = await KnockAsync();
        var head = new byte[5];
        BinaryPrimitives.WriteInt32BigEndian(head, int.MaxValue);
        head[4] = 1;
        await large.SendAsync(head, _stop.Token);
        Assert.True(await IsHungUpOnAsync(large));

        using var odd = await KnockAsync();
        await odd.SendAsync(Message(1, Encoding.UTF8.GetBytes($$"""{"version":{{FleetWire.Version}}}""")), _stop.Token);
        await odd.ReceiveAsync(new byte[4096], _stop.Token);  // How to start
        await odd.SendAsync(Message(3, """{"web":8081,"redirector":42127,"quality":3660,"connections":[-5],"levels":[3659]}"""u8.ToArray()), _stop.Token);
        Assert.True(await IsHungUpOnAsync(odd));
    }

    [Fact]
    public async Task A_connection_that_nobody_waits_for_is_hung_up_on()
    {
        using var odd = new Socket(AddressFamily.Unix, SocketType.Stream, ProtocolType.Unspecified);
        await odd.ConnectAsync(new UnixDomainSocketEndPoint(Place), _stop.Token);
        await odd.SendAsync((byte[])[FleetWire.GuestConnection, .. new byte[FleetWire.TokenLength]], _stop.Token);

        Assert.True(await IsHungUpOnAsync(odd));
    }

    private async Task<bool> IsHungUpOnAsync(Socket socket)
    {
        try
        {
            return await socket.ReceiveAsync(new byte[1], _stop.Token) == 0;
        }
        catch (SocketException)
        {
            return true;  // Something that we sent was not even read
        }
    }

    private async Task<Socket> KnockAsync()
    {
        var socket = new Socket(AddressFamily.Unix, SocketType.Stream, ProtocolType.Unspecified);
        await socket.ConnectAsync(new UnixDomainSocketEndPoint(Place), _stop.Token);
        try
        {
            await socket.SendAsync(new[] { FleetWire.Talk }, _stop.Token);
        }
        catch (SocketException)
        {
            // There are too many already, and the door was quicker
        }
        return socket;
    }

    private static byte[] Message(byte kind, byte[] content)
    {
        var head = new byte[5];
        BinaryPrimitives.WriteInt32BigEndian(head, content.Length);
        head[4] = kind;
        return [.. head, .. content];
    }

    private async Task<string> ReadAllAsync(Socket socket)
    {
        using var all = new MemoryStream();
        var buffer = new byte[16 * 1024];
        while (await socket.ReceiveAsync(buffer, _stop.Token) is > 0 and var length)
        {
            all.Write(buffer, 0, length);
        }
        return Encoding.ASCII.GetString(all.ToArray());
    }

    internal sealed class GameOfATest : IServerSession, IDisposable
    {
        private readonly TaskCompletionSource _ended = new(TaskCreationOptions.RunContinuationsAsynchronously);
        private readonly TcpListener _redirector = new(IPAddress.Loopback, 0);
        private bool _hasCrashed;

        public GameOfATest()
        {
            Web.Start();
            _redirector.Start();
            int web = PortOf(Web.LocalEndpoint), redirector = PortOf(_redirector.LocalEndpoint);
            Ports = new ServerPorts(web, redirector) { Quality = PortOf(Quality.Client.LocalEndPoint!), Levels = [PortOf(Level.Client.LocalEndPoint!)] };
        }

        public TcpListener Web { get; } = new(IPAddress.Loopback, 0);

        public UdpClient Quality { get; } = new(new IPEndPoint(IPAddress.Loopback, 0));

        public UdpClient Level { get; } = new(new IPEndPoint(IPAddress.Loopback, 0));

        public ServerSize? Size { get; set; }

        public ServerRules? Rules { get; set; }

        public bool LetsGo { get; set; } = true;

        /// <summary>What the game server writes when it lets go of a player, or of all at its end (null).</summary>
        public Action<SaveKey?>? Saving { get; set; }

        public bool IsStopped { get; private set; }

        public ConcurrentQueue<string> Heard { get; } = [];

        public ConcurrentQueue<IPAddress> Lines { get; } = [];

        public ServerPorts Ports { get; }

        public Task Ended => _ended.Task;

        public void Crash()
        {
            _hasCrashed = true;
            _ended.TrySetResult();
        }

        public void Kill() => Crash();

        public Task<bool> AnswersAsync(CancellationToken cancellation) => Task.FromResult(true);

        public IGuestLine OpenLine(IPAddress from)
        {
            Lines.Enqueue(from);
            return new LocalLine(Ports, from);
        }

        public Task AdmitAsync(Player player, SignInTicket ticket) => Hear($"admit {player.Save} {player.Name} {player.Picture?.Number}{(player.ShowsNewItems ? " with new items" : "")} {ticket.Value}");

        public List<string> Said { get; } = [];

        public Task SayAsync(string text)
        {
            Said.Add(text);
            return Task.CompletedTask;
        }

        public Task MuteAsync(SaveKey save, TimeSpan? length) => Hear($"mute {save} {length?.TotalSeconds}");

        /// <summary>What the game server does with a change that the host wants.</summary>
        public Func<SaveKey, AccountChange, ChangeAnswer?>? Changing { get; set; }

        public async Task<ChangeAnswer?> ChangeAsync(SaveKey save, AccountChange change, CancellationToken cancellation)
        {
            await Hear($"change {change.Kind} {change.What}");
            return Changing is null ? null : await Task.Run(() => Changing(save, change), CancellationToken.None);  // Beside everything else, as the real one
        }

        public async Task<bool> ReleaseAsync(SaveKey save, CancellationToken cancellation)
        {
            await Hear($"release {save}");
            Saving?.Invoke(save);
            return LetsGo;
        }

        public Task<bool> StopAsync()
        {
            if (!IsStopped && !_hasCrashed)
            {
                Saving?.Invoke(null);
            }
            IsStopped = true;
            _ended.TrySetResult();
            return Task.FromResult(!_hasCrashed);
        }

        public ValueTask DisposeAsync() => ValueTask.CompletedTask;

        public void Dispose()
        {
            Web.Dispose();
            _redirector.Dispose();
            Quality.Dispose();
            Level.Dispose();
        }

        private Task Hear(string what)
        {
            Heard.Enqueue(what);
            return Task.CompletedTask;
        }

        private static int PortOf(EndPoint place) => ((IPEndPoint)place).Port;
    }
}
