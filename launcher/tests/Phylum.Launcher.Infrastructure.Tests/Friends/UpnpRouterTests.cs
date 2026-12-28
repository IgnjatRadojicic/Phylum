using System.Buffers.Binary;
using System.Net;
using System.Net.Sockets;
using System.Text;
using Microsoft.Extensions.Logging.Abstractions;
using Phylum.Launcher.Application.Friends;
using Phylum.Launcher.Infrastructure.Friends;

namespace Phylum.Launcher.Infrastructure.Tests.Friends;

public sealed class UpnpRouterTests : IDisposable
{
    private readonly PretendRouter _router = new();
    private readonly CancellationTokenSource _stop = new(TimeSpan.FromSeconds(45));

    private static readonly TimeSpan Patient = TimeSpan.FromSeconds(20);

    public void Dispose()
    {
        _router.Dispose();
        _stop.Dispose();
    }

    private Task<RouterDoor> OpenAsync() =>
        new UpnpRouter(new PublicAddress { Servers = [("127.0.0.1", _router.StunPort)] }, NullLogger<UpnpRouter>.Instance) { Everybody = _router.SearchPlace, SearchTime = Patient }.OpenAsync(42200, _stop.Token);

    [Fact]
    public async Task Opens_the_port_and_closes_it_again()
    {
        var door = await OpenAsync();

        Assert.Equal(RouterAnswer.Open, door.Answer);
        Assert.Equal(new IPEndPoint(_router.Outside, 42200), door.Outside);
        var mapping = Assert.Single(_router.Calls, call => call.Contains("AddPortMapping", StringComparison.Ordinal));
        Assert.Contains("<NewInternalClient>127.0.0.1</NewInternalClient>", mapping, StringComparison.Ordinal);
        Assert.Contains("<NewProtocol>UDP</NewProtocol>", mapping, StringComparison.Ordinal);

        await door.DisposeAsync();
        Assert.Contains(_router.Calls, call => call.Contains("DeletePortMapping", StringComparison.Ordinal));
    }

    [Fact]
    public async Task The_port_follows_this_computer_to_another_address()
    {
        var here = IPAddress.Parse("192.168.1.20");
        var router = new UpnpRouter(new PublicAddress { Servers = [] }, NullLogger<UpnpRouter>.Instance)
        {
            Everybody = _router.SearchPlace,
            SearchTime = Patient,
            RenewEvery = TimeSpan.FromMilliseconds(100),
            OwnAddress = (_, _) => Task.FromResult(here),
        };
        await using var door = await router.OpenAsync(42200, _stop.Token);
        await UntilAsync(() => Mappings().Count >= 3);  // Asked for again and again
        Assert.All(Mappings(), call => Assert.Contains("192.168.1.20", call, StringComparison.Ordinal));
        Assert.DoesNotContain(Calls(), IsClosing);

        here = IPAddress.Parse("192.168.1.77");
        await UntilAsync(() => Mappings().Any(call => call.Contains("192.168.1.77", StringComparison.Ordinal)));

        var calls = Calls();
        Assert.InRange(calls.FindIndex(IsClosing), 0, calls.FindIndex(call => call.Contains("192.168.1.77", StringComparison.Ordinal)));

        static bool IsClosing(string call) => call.Contains("DeletePortMapping", StringComparison.Ordinal);
        List<string> Calls()
        {
            lock (_router.Calls)
            {
                return [.. _router.Calls];
            }
        }
        List<string> Mappings() => Calls().FindAll(call => call.Contains("AddPortMapping", StringComparison.Ordinal));
        async Task UntilAsync(Func<bool> isSo)
        {
            while (!isSo())
            {
                await Task.Delay(20, _stop.Token);
            }
        }
    }

    [Fact]
    public async Task A_router_that_knows_only_forever_gets_that()
    {
        _router.IsOnlyForever = true;

        await using var door = await OpenAsync();

        Assert.Equal(RouterAnswer.Open, door.Answer);
        Assert.Contains("<NewLeaseDuration>0<", _router.Calls.Last(call => call.Contains("AddPortMapping", StringComparison.Ordinal)), StringComparison.Ordinal);
    }

    [Theory]
    [InlineData("192.168.1.2")]
    [InlineData("10.0.0.2")]
    [InlineData("172.16.0.2")]
    public async Task Behind_a_second_router_the_first_stays_open_and_the_code_has_the_public_address(string told)
    {
        _router.Told = IPAddress.Parse(told);

        await using var door = await OpenAsync();

        Assert.Equal((RouterAnswer.SecondRouter, new IPEndPoint(_router.Outside, 42200)), (door.Answer, door.Outside));
        Assert.DoesNotContain(_router.Calls, call => call.Contains("DeletePortMapping", StringComparison.Ordinal));
    }

    [Theory]
    [InlineData("100.70.1.2")]
    [InlineData("192.0.0.2")]  // DS-Lite: the provider's router has the real one
    public async Task A_provider_that_shares_one_address_is_noticed(string told)
    {
        _router.Told = IPAddress.Parse(told);

        await using var door = await OpenAsync();

        Assert.Equal((RouterAnswer.Shared, null), (door.Answer, door.Outside));
        Assert.Contains(_router.Calls, call => call.Contains("DeletePortMapping", StringComparison.Ordinal));
    }

    [Fact]
    public async Task The_routers_word_counts_when_a_VPN_hides_this_computer()
    {
        _router.Told = IPAddress.Parse("8.8.4.4");

        await using var door = await OpenAsync();

        Assert.Equal((RouterAnswer.Open, new IPEndPoint(_router.Told, 42200)), (door.Answer, door.Outside));
    }

    [Fact]
    public async Task Without_a_helpful_router_the_player_has_to_do_it()
    {
        _router.IsSilent = true;

        await using var door = await OpenAsync();

        Assert.Equal((RouterAnswer.ByHand, new IPEndPoint(_router.Outside, 42200)), (door.Answer, door.Outside));
    }

    [Fact]
    public async Task Nobody_else_is_asked_when_the_router_tells_the_address()
    {
        await using var door = await OpenAsync();

        Assert.Equal(0, _router.StunQuestions);
    }

    [Fact]
    public async Task A_router_that_opens_but_answers_too_late_is_told_to_close()
    {
        _router.Delay = TimeSpan.FromSeconds(6);

        await using var door = await OpenAsync();

        Assert.Equal(RouterAnswer.ByHand, door.Answer);
        Assert.Contains(_router.Calls, call => call.Contains("DeletePortMapping", StringComparison.Ordinal));
    }

    [Fact]
    public async Task Who_gives_up_meanwhile_leaves_no_open_port()
    {
        _router.Delay = TimeSpan.FromSeconds(3);
        using var gaveUp = new CancellationTokenSource();
        var opening = new UpnpRouter(new PublicAddress { Servers = [] }, NullLogger<UpnpRouter>.Instance) { Everybody = _router.SearchPlace, SearchTime = Patient }.OpenAsync(42200, gaveUp.Token);
        while (_router.Calls.Count == 0)
        {
            await Task.Delay(20, _stop.Token);
        }
        await gaveUp.CancelAsync();

        await Assert.ThrowsAnyAsync<OperationCanceledException>(() => opening);
        Assert.Contains(_router.Calls, call => call.Contains("DeletePortMapping", StringComparison.Ordinal));
    }

    [Fact]
    public async Task A_router_that_opens_without_a_readable_word_has_opened()
    {
        _router.SaysNothing = true;

        await using var door = await OpenAsync();

        Assert.Equal((RouterAnswer.Open, new IPEndPoint(_router.Outside, 42200)), (door.Answer, door.Outside));
    }

    /// <summary>Answers on this computer as a router would, and as a STUN server.</summary>
    private sealed class PretendRouter : IDisposable
    {
        private const string Service = "urn:schemas-upnp-org:service:WANIPConnection:1";

        private readonly UdpClient _search = new(new IPEndPoint(IPAddress.Loopback, 0)), _stun = new(new IPEndPoint(IPAddress.Loopback, 0));
        private readonly TcpListener _web = new(IPAddress.Loopback, 0);

        public PretendRouter()
        {
            Told = Outside;
            _web.Start();
            _ = SearchAsync();
            _ = StunAsync();
            _ = WebAsync();
        }

        public IPAddress Outside { get; } = IPAddress.Parse("9.8.7.6");
        public IPAddress Told { get; set; }
        public bool IsSilent { get; set; }
        public bool IsOnlyForever { get; set; }
        public bool SaysNothing { get; set; }

        /// <summary>How long it takes to open a port. The port is open then all the same.</summary>
        public TimeSpan Delay { get; set; }

        public int StunQuestions { get; private set; }
        public List<string> Calls { get; } = [];
        public IPEndPoint SearchPlace => (IPEndPoint)_search.Client.LocalEndPoint!;
        public int StunPort => ((IPEndPoint)_stun.Client.LocalEndPoint!).Port;

        public void Dispose()
        {
            _search.Dispose();
            _stun.Dispose();
            _web.Dispose();
        }

        private async Task SearchAsync()
        {
            while (true)
            {
                var question = await _search.ReceiveAsync();
                if (!IsSilent)
                {
                    await _search.SendAsync(Encoding.ASCII.GetBytes($"HTTP/1.1 200 OK\r\nST: x\r\nLocation: http://{_web.LocalEndpoint}/root.xml\r\n\r\n"), question.RemoteEndPoint);
                }
            }
        }

        private async Task StunAsync()
        {
            while (true)
            {
                var question = await _stun.ReceiveAsync();
                ++StunQuestions;
                var answer = new byte[32];
                BinaryPrimitives.WriteUInt32BigEndian(answer, 0x0101_000C);
                question.Buffer.AsSpan(4, 16).CopyTo(answer.AsSpan(4));
                BinaryPrimitives.WriteUInt32BigEndian(answer.AsSpan(20), 0x0020_0008);
                answer[25] = 1;
                BinaryPrimitives.WriteUInt32BigEndian(answer.AsSpan(28), BinaryPrimitives.ReadUInt32BigEndian(Outside.GetAddressBytes()) ^ 0x2112A442);
                await _stun.SendAsync(answer, question.RemoteEndPoint);
            }
        }

        private async Task WebAsync()
        {
            while (true)
            {
                _ = AnswerAsync(await _web.AcceptTcpClientAsync());
            }
        }

        private async Task AnswerAsync(TcpClient connection)
        {
            using (connection)
            {
                var stream = connection.GetStream();
                var text = "";
                var buffer = new byte[8192];
                while (!IsWhole(text) && await stream.ReadAsync(buffer) is > 0 and var length)
                {
                    text += Encoding.UTF8.GetString(buffer, 0, length);
                }
                var (status, body) = Answer(text);
                if (text.Contains("AddPortMapping", StringComparison.Ordinal))
                {
                    await Task.Delay(Delay);
                }
                await stream.WriteAsync(Encoding.UTF8.GetBytes($"HTTP/1.1 {status}\r\nContent-Type: text/xml\r\nContent-Length: {Encoding.UTF8.GetByteCount(body)}\r\nConnection: close\r\n\r\n{body}"));
            }
        }

        private static bool IsWhole(string text) => text.StartsWith("GET", StringComparison.Ordinal) ? text.EndsWith("\r\n\r\n", StringComparison.Ordinal) : text.Contains("Envelope>", StringComparison.Ordinal);

        private (string Status, string Body) Answer(string request)
        {
            if (request.StartsWith("GET", StringComparison.Ordinal))
            {
                return ("200 OK", $"""<root xmlns="urn:schemas-upnp-org:device-1-0"><device><deviceList><device><serviceList><service><serviceType>{Service}</serviceType><controlURL>/control</controlURL></service></serviceList></device></deviceList></device></root>""");
            }
            lock (Calls)
            {
                Calls.Add(request);
            }
            if (SaysNothing)
            {
                return ("200 OK", "");
            }
            return IsOnlyForever && request.Contains("AddPortMapping", StringComparison.Ordinal) && !request.Contains("<NewLeaseDuration>0<", StringComparison.Ordinal)
                ? ("500 Error", "<e><errorCode>725</errorCode></e>")
                : ("200 OK", $"<e><NewExternalIPAddress>{Told}</NewExternalIPAddress></e>");
        }
    }
}
