using System.Collections.Concurrent;
using System.Net;
using System.Net.Sockets;
using System.Security.Cryptography;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Launcher.Infrastructure.Friends;
using Phylum.Launcher.Quic;

namespace Phylum.Launcher.Infrastructure.Tests.Friends;

/// <summary>A stand-in for the game server and one for the game, with both launchers' ends in between.</summary>
public sealed class RelayTests : IAsyncLifetime, IDisposable
{
    private static readonly IPAddress Friend = IPAddress.Parse("127.0.0.2");

    private readonly CancellationTokenSource _stop = new(TimeSpan.FromSeconds(45));
    private readonly TcpListener _web = new(IPAddress.Loopback, 0), _redirector = new(IPAddress.Loopback, 0);
    private readonly UdpClient _level = new(new IPEndPoint(IPAddress.Loopback, 0)), _otherLevel = new(new IPEndPoint(IPAddress.Loopback, 0));
    private readonly PeerIdentity _host = new(ProfileKey.New().ToArray()), _guest = new(ProfileKey.New().ToArray());
    private QuicLinkListener _listener = null!;
    private QuicLink _here = null!, _there = null!;
    private HostRelay _hostRelay = null!;
    private GuestRelay _guestRelay = null!;

    public async Task InitializeAsync()
    {
        _web.Start();
        _redirector.Start();
        _listener = QuicLinkListener.Open(_host, new IPEndPoint(IPAddress.Loopback, 0));
        var connecting = QuicLink.ConnectAsync(_guest, new IPEndPoint(IPAddress.Loopback, _listener.Port), SHA256.HashData(_host.PublicKey), _stop.Token);
        _there = await _listener.AcceptAsync(_stop.Token);
        _here = (await connecting)!;
        var ports = new ServerPorts(PortOf(_web.LocalEndpoint), PortOf(_redirector.LocalEndpoint)) { Levels = [PortOf(_level.Client.LocalEndPoint!), PortOf(_otherLevel.Client.LocalEndPoint!)] };
        _hostRelay = new HostRelay(_there, ports, new LocalLine(ports, Friend));
        // Both ends are on one computer here, and the server's levels have their ports already. So the friend's give way
        _guestRelay = (await GuestRelay.OpenAsync(_here, ports, (from, to) => _told.Add((from, to))))!;
        (LevelHere, OtherLevelHere) = (_guestRelay.Ports.MovedLevels[ports.Levels[0]], _guestRelay.Ports.MovedLevels[ports.Levels[1]]);
        Assert.Equal([(ports.Levels[0], LevelHere), (ports.Levels[1], OtherLevelHere)], _told);
    }

    private readonly List<(int From, int To)> _told = [];

    private int LevelHere { get; set; }

    private int OtherLevelHere { get; set; }

    private static int PortOf(EndPoint place) => ((IPEndPoint)place).Port;

    public async Task DisposeAsync()
    {
        await _guestRelay.DisposeAsync();
        await _hostRelay.DisposeAsync();
        await _here.DisposeAsync();
        await _there.DisposeAsync();
        await _listener.DisposeAsync();
    }

    public void Dispose()
    {
        _web.Dispose();
        _redirector.Dispose();
        _level.Dispose();
        _otherLevel.Dispose();
        _stop.Dispose();
    }

    [Fact]
    public async Task A_page_comes_across_and_the_server_sees_the_friends_own_address()
    {
        using var game = new TcpClient();
        await game.ConnectAsync(IPAddress.Loopback, _guestRelay.Ports.Changes[80], _stop.Token);
        await game.GetStream().WriteAsync("GET /"u8.ToArray(), _stop.Token);

        using var server = await _web.AcceptTcpClientAsync(_stop.Token);
        Assert.Equal(Friend, ((IPEndPoint)server.Client.RemoteEndPoint!).Address);
        var question = new byte[5];
        await server.GetStream().ReadExactlyAsync(question, _stop.Token);
        Assert.Equal("GET /"u8.ToArray(), question);
        var page = RandomNumberGenerator.GetBytes(500_000);
        await server.GetStream().WriteAsync(page, _stop.Token);
        server.Close();

        var got = new MemoryStream();
        await game.GetStream().CopyToAsync(got, _stop.Token);
        Assert.Equal(page, got.ToArray());
    }

    [Fact]
    public async Task The_friends_game_goes_where_the_port_is_free()
    {
        // The stand-in server is on this computer as well and has the ports, so both had to move
        Assert.Equal(2, _guestRelay.Ports.Moved.Count);
        Assert.Equal(_guestRelay.Ports.Moved[_guestRelay.Ports.Redirector], _guestRelay.Ports.Changes[42127]);

        using var game = new TcpClient();
        await game.ConnectAsync(IPAddress.Loopback, _guestRelay.Ports.Changes[42127], _stop.Token);
        using var server = await _redirector.AcceptTcpClientAsync(_stop.Token);
        Assert.Equal(1, _hostRelay.Connections);
        game.Close();
        Assert.Equal(0, await server.GetStream().ReadAsync(new byte[1], _stop.Token));
    }

    [Fact]
    public async Task Another_port_of_the_host_is_none_of_the_friends_business()
    {
        using var secret = new TcpListener(IPAddress.Loopback, 0);
        secret.Start();
        var port = PortOf(secret.LocalEndpoint);

        await using var stream = await _here.OpenStreamAsync(_stop.Token);
        await stream.WriteAsync(new[] { (byte)(port >> 8), (byte)port }, _stop.Token);

        Assert.Equal(0, await stream.ReadAsync(new byte[1], _stop.Token));
        Assert.False(secret.Pending());
    }

    [Fact]
    public async Task Each_level_has_a_way_of_its_own()
    {
        using var first = new UdpClient(new IPEndPoint(IPAddress.Loopback, 0));
        using var second = new UdpClient(new IPEndPoint(IPAddress.Loopback, 0));
        var level = new IPEndPoint(IPAddress.Loopback, LevelHere);
        await first.SendAsync(new byte[] { 1 }, level, _stop.Token);
        var fromFirst = await _level.ReceiveAsync(_stop.Token);
        await second.SendAsync(new byte[] { 2 }, level, _stop.Token);
        var fromSecond = await _level.ReceiveAsync(_stop.Token);
        Assert.Equal(Friend, fromFirst.RemoteEndPoint.Address);
        Assert.NotEqual(fromFirst.RemoteEndPoint.Port, fromSecond.RemoteEndPoint.Port);

        await _level.SendAsync(new byte[] { 20 }, fromSecond.RemoteEndPoint, _stop.Token);
        await _level.SendAsync(new byte[] { 10 }, fromFirst.RemoteEndPoint, _stop.Token);

        Assert.Equal([10], (await first.ReceiveAsync(_stop.Token)).Buffer);
        Assert.Equal([20], (await second.ReceiveAsync(_stop.Token)).Buffer);
    }

    [Fact]
    public async Task Two_levels_at_once_do_not_mix()
    {
        using var game = new UdpClient(new IPEndPoint(IPAddress.Loopback, 0));
        await game.SendAsync(new byte[] { 1 }, new IPEndPoint(IPAddress.Loopback, LevelHere), _stop.Token);
        await game.SendAsync(new byte[] { 2 }, new IPEndPoint(IPAddress.Loopback, OtherLevelHere), _stop.Token);
        var first = await _level.ReceiveAsync(_stop.Token);
        var second = await _otherLevel.ReceiveAsync(_stop.Token);
        Assert.Equal([1], first.Buffer);
        Assert.Equal([2], second.Buffer);

        await _otherLevel.SendAsync(new byte[] { 20 }, second.RemoteEndPoint, _stop.Token);
        var answer = await game.ReceiveAsync(_stop.Token);
        Assert.Equal([20], answer.Buffer);
        Assert.Equal(OtherLevelHere, answer.RemoteEndPoint.Port);
    }

    [Fact]
    public async Task A_level_that_the_server_does_not_have_leads_nowhere()
    {
        Assert.True(_here.TrySend([3, 0], [1]));
        Assert.True(_here.TrySend([2, 0], [2]));

        Assert.Equal([2], (await _otherLevel.ReceiveAsync(_stop.Token)).Buffer);
        Assert.Equal(0, _level.Available);
    }

    [Fact]
    public async Task Only_packets_that_always_fit_are_let_through()
    {
        using var game = new UdpClient(new IPEndPoint(IPAddress.Loopback, 0));
        var level = new IPEndPoint(IPAddress.Loopback, LevelHere);
        await game.SendAsync(new byte[1464], level, _stop.Token);
        await game.SendAsync(new byte[1172], level, _stop.Token);

        Assert.Equal(1172, (await _level.ReceiveAsync(_stop.Token)).Buffer.Length);
    }

    [Fact]
    public async Task A_game_that_breaks_its_connections_off_does_not_spoil_the_end()
    {
        for (var i = 0; i < 200; ++i)
        {
            var game = new Socket(AddressFamily.InterNetwork, SocketType.Stream, ProtocolType.Tcp) { LingerState = new LingerOption(true, 0) };
            await game.ConnectAsync(IPAddress.Loopback, _guestRelay.Ports.Changes[80], _stop.Token);
            game.Dispose();  // Not closed but broken off
        }

        await _guestRelay.DisposeAsync();
    }

    [Fact]
    public async Task A_packet_that_is_too_large_does_not_end_the_level()
    {
        using var game = new UdpClient(new IPEndPoint(IPAddress.Loopback, 0));
        var level = new IPEndPoint(IPAddress.Loopback, LevelHere);
        await game.SendAsync(new byte[] { 1 }, level, _stop.Token);
        var first = await _level.ReceiveAsync(_stop.Token);
        await game.SendAsync(new byte[9000], level, _stop.Token);
        await _level.SendAsync(new byte[9000], first.RemoteEndPoint, _stop.Token);

        await game.SendAsync(new byte[] { 2 }, level, _stop.Token);
        Assert.Equal([2], (await _level.ReceiveAsync(_stop.Token)).Buffer);
        await _level.SendAsync(new byte[] { 3 }, first.RemoteEndPoint, _stop.Token);
        Assert.Equal([3], (await game.ReceiveAsync(_stop.Token)).Buffer);
    }
}
