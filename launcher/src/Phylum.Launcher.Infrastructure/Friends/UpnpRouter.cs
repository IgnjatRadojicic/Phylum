using System.Globalization;
using System.Net;
using System.Net.NetworkInformation;
using System.Net.Sockets;
using System.Text;
using System.Xml;
using System.Xml.Linq;
using Microsoft.Extensions.Logging;
using Phylum.Launcher.Application.Friends;

namespace Phylum.Launcher.Infrastructure.Friends;

/// <summary>Asks the home's router to let friends in on one port (UPnP). Closed again at the end, and by the router itself after an hour if we cannot.</summary>
internal sealed partial class UpnpRouter(PublicAddress publicAddress, ILogger<UpnpRouter> logger) : IRouter
{
    private const int LeaseSeconds = 3600, LargestAnswer = 256 * 1024;

    private static readonly TimeSpan AnswerTime = TimeSpan.FromSeconds(5);

    /// <summary>A router answers within one second. Tests wait longer: on a busy computer their router may not get its turn.</summary>
    internal TimeSpan SearchTime { get; init; } = TimeSpan.FromSeconds(3);

    /// <summary>Much more often than needed for an hour's lease: after the computer has slept, or got another address, friends soon find it again.</summary>
    internal TimeSpan RenewEvery { get; init; } = TimeSpan.FromMinutes(5);

    /// <summary>Which of this computer's addresses the router at that place knows it by.</summary>
    internal Func<Uri, CancellationToken, Task<IPAddress>> OwnAddress { get; init; } = OwnAddressAsync;

    /// <summary>What a router calls the part of it that leads to the internet.</summary>
    private static readonly string[] Services = ["urn:schemas-upnp-org:service:WANIPConnection:2", "urn:schemas-upnp-org:service:WANIPConnection:1", "urn:schemas-upnp-org:service:WANPPPConnection:1"];

    /// <summary>No document type, and nothing from elsewhere: the answer comes from some device.</summary>
    private static readonly XmlReaderSettings Strict = new() { DtdProcessing = DtdProcessing.Prohibit, XmlResolver = null };

    /// <summary>Where all devices of a home listen for questions. Another place only in tests.</summary>
    internal IPEndPoint Everybody { get; init; } = new(IPAddress.Parse("239.255.255.250"), 1900);

    public async Task<RouterDoor> OpenAsync(int port, CancellationToken cancellation)
    {
        Door? door = null;
        try
        {
            door = await OpenDoorAsync(port, cancellation);
        }
        catch (Exception fault) when (IsTheirs(fault, cancellation))
        {
            LogFailed(fault);
        }
        if (door?.Outside is { } told && !IsPrivate(told))
        {
            return new RouterDoor(RouterAnswer.Open, new IPEndPoint(told, port), door);
        }
        // Behind a second router the first one's own address is no place on the internet
        var isSecond = door?.Outside is not null;
        if (isSecond && !IsOfAHome(door!.Outside!))
        {
            await door.DisposeAsync();
            return new RouterDoor(RouterAnswer.Shared, null, null);
        }
        IPAddress? seen;
        try
        {
            seen = await publicAddress.FindAsync(cancellation);
        }
        catch when (door is not null)
        {
            await door.DisposeAsync();
            throw;
        }
        var outside = seen is null ? null : new IPEndPoint(seen, port);
        if (isSecond)
        {
            return new RouterDoor(RouterAnswer.SecondRouter, outside, door);  // This one stays open: the player may open the other
        }
        return new RouterDoor(door is null || outside is null ? RouterAnswer.ByHand : RouterAnswer.Open, outside, door);
    }

    /// <summary>Not on the internet: a home's, a provider's inner network (100.64.0.0/10, or 192.0.0.0/24 with DS-Lite), one for tests, or none.</summary>
    internal static bool IsPrivate(IPAddress address) => address.GetAddressBytes() is
        [0 or 10 or 127, ..] or [172, >= 16 and <= 31, ..] or [192, 168, ..] or [192, 0, 0, _] or [169, 254, ..] or [100, >= 64 and <= 127, ..]
        or [198, 18 or 19, ..] or [>= 224, ..];

    /// <summary>One that a home's router gives out. Some providers use them as well, and nobody can tell from here.</summary>
    private static bool IsOfAHome(IPAddress address) => address.GetAddressBytes() is [10, ..] or [172, >= 16 and <= 31, ..] or [192, 168, ..];

    private async Task<Door?> OpenDoorAsync(int port, CancellationToken cancellation)
    {
        // Straight to the router, whatever proxy the computer uses, and never led elsewhere by it
        var http = new HttpClient(new SocketsHttpHandler { UseProxy = false, AllowAutoRedirect = false }) { Timeout = AnswerTime, MaxResponseContentBufferSize = LargestAnswer };
        Door? door = null;
        try
        {
            foreach (var description in await SearchAsync(cancellation))
            {
                if (await DescribeAsync(http, description, cancellation) is not { } device)
                {
                    continue;  // Another device may be the router
                }
                foreach (var service in device.Descendants().Where(element => element.Name.LocalName == "service"))
                {
                    var type = ValueOf(service, "serviceType");
                    if (!Services.Contains(type) || !Uri.TryCreate(description, ValueOf(service, "controlURL"), out var control) || control.Scheme != Uri.UriSchemeHttp || control.Host != description.Host)
                    {
                        continue;
                    }
                    var attempt = new Door(http, control, type, port, await OwnAddress(description, cancellation), RenewEvery, OwnAddress, logger);
                    try
                    {
                        if (await attempt.TryOpenAsync(cancellation))
                        {
                            return door = attempt;
                        }
                    }
                    catch (Exception fault)
                    {
                        await attempt.CloseAsync();  // The port may be open all the same: only the answer did not come
                        if (!IsTheirs(fault, cancellation))
                        {
                            throw;
                        }
                        LogFailed(fault);
                    }
                }
            }
            return null;
        }
        finally
        {
            if (door is null)
            {
                http.Dispose();
            }
        }
    }

    private static bool IsTheirs(Exception fault, CancellationToken cancellation) =>
        fault is HttpRequestException or SocketException or IOException or XmlException or UriFormatException or NotSupportedException or InvalidOperationException
        || fault is OperationCanceledException && !cancellation.IsCancellationRequested;

    private async Task<XElement?> DescribeAsync(HttpClient http, Uri description, CancellationToken cancellation)
    {
        try
        {
            return Read(await http.GetStringAsync(description, cancellation));
        }
        catch (Exception fault) when (IsTheirs(fault, cancellation))
        {
            LogFailed(fault);
            return null;
        }
    }

    /// <summary>The descriptions of all routers that answer. Only from devices of this home, and only their own.</summary>
    private async Task<IReadOnlyList<Uri>> SearchAsync(CancellationToken cancellation)
    {
        using var socket = new Socket(AddressFamily.InterNetwork, SocketType.Dgram, ProtocolType.Udp);
        socket.Bind(new IPEndPoint(Everybody.Address.Equals(IPAddress.Loopback) ? IPAddress.Loopback : OutwardAddress() ?? IPAddress.Any, 0));
        foreach (var version in (int[])[1, 2])
        {
            var question = $"M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\nMX: 2\r\nST: urn:schemas-upnp-org:device:InternetGatewayDevice:{version}\r\n\r\n";
            await socket.SendToAsync(Encoding.ASCII.GetBytes(question), Everybody, cancellation);
        }
        var found = new List<Uri>();
        var buffer = new byte[2048];
        using var time = CancellationTokenSource.CreateLinkedTokenSource(cancellation);
        time.CancelAfter(SearchTime);
        try
        {
            while (found.Count < 4)
            {
                var received = await socket.ReceiveFromAsync(buffer, new IPEndPoint(IPAddress.Any, 0), time.Token);
                var from = ((IPEndPoint)received.RemoteEndPoint).Address;
                var place = Encoding.ASCII.GetString(buffer, 0, received.ReceivedBytes).Split("\r\n")
                    .FirstOrDefault(line => line.StartsWith("LOCATION:", StringComparison.OrdinalIgnoreCase))?["LOCATION:".Length..].Trim();
                if (Uri.TryCreate(place, UriKind.Absolute, out var description) && description.Scheme == Uri.UriSchemeHttp && description.Host == from.ToString() && IsPrivate(from) && !found.Contains(description))
                {
                    found.Add(description);
                    time.CancelAfter(TimeSpan.FromMilliseconds(500));  // The router is found. Others may still be on their way
                }
            }
        }
        catch (OperationCanceledException) when (!cancellation.IsCancellationRequested)
        {
            // That was all
        }
        return found;
    }

    private static IPAddress? OutwardAddress() =>
        NetworkInterface.GetAllNetworkInterfaces()
            .Where(network => network.OperationalStatus == OperationalStatus.Up)
            .Select(network => network.GetIPProperties())
            .Where(network => network.GatewayAddresses.Any(gateway => gateway.Address.AddressFamily == AddressFamily.InterNetwork))
            .SelectMany(network => network.UnicastAddresses)
            .FirstOrDefault(entry => entry.Address.AddressFamily == AddressFamily.InterNetwork)?.Address;

    private static async Task<IPAddress> OwnAddressAsync(Uri router, CancellationToken cancellation)
    {
        using var probe = new Socket(AddressFamily.InterNetwork, SocketType.Dgram, ProtocolType.Udp);
        await probe.ConnectAsync(IPAddress.Parse(router.Host), router.Port, cancellation);
        return ((IPEndPoint)probe.LocalEndPoint!).Address;
    }

    private static XElement Read(string text)
    {
        using var reader = XmlReader.Create(new StringReader(text), Strict);
        return XElement.Load(reader);
    }

    private static string ValueOf(XElement parent, string name) => parent.Elements().FirstOrDefault(element => element.Name.LocalName == name)?.Value.Trim() ?? "";

    [LoggerMessage(LogLevel.Information, "The router could not be asked")]
    private partial void LogFailed(Exception fault);

    /// <summary>The router's promise to lead one port to this computer.</summary>
    private sealed partial class Door(HttpClient http, Uri control, string service, int port, IPAddress here, TimeSpan renewEvery, Func<Uri, CancellationToken, Task<IPAddress>> ownAddress, ILogger logger) : IAsyncDisposable
    {
        private const string OnlyForever = "725";

        private readonly CancellationTokenSource _stop = new();
        private Task _renewing = Task.CompletedTask;
        private bool _isForever;

        public IPAddress? Outside { get; private set; }

        public async Task<bool> TryOpenAsync(CancellationToken cancellation)
        {
            var (isDone, answer) = await MapAsync(LeaseSeconds, cancellation);
            if (!isDone && answer.Descendants().Any(element => element.Name.LocalName == "errorCode" && element.Value == OnlyForever))
            {
                _isForever = true;
                (isDone, answer) = await MapAsync(0, cancellation);  // Then it stays until we close it
            }
            if (!isDone)
            {
                LogRefused(answer.Value.Trim());
                return false;
            }
            _renewing = RenewAsync();
            try
            {
                var (hasTold, told) = await CallAsync("GetExternalIPAddress", [], cancellation);
                var text = told.Descendants().FirstOrDefault(element => element.Name.LocalName == "NewExternalIPAddress")?.Value;
                Outside = hasTold && IPAddress.TryParse(text, out var address) && address.AddressFamily == AddressFamily.InterNetwork ? address : null;
            }
            catch (Exception fault) when (IsTheirs(fault, cancellation))
            {
                LogNoAddress(fault);  // The port is open all the same, and the public server knows our address
            }
            return true;
        }

        public async ValueTask DisposeAsync()
        {
            await CloseAsync();
            http.Dispose();
        }

        /// <summary>Only the port. The connection to the router stays, for another try.</summary>
        public async Task CloseAsync()
        {
            await _stop.CancelAsync();
            await _renewing;
            try
            {
                using var time = new CancellationTokenSource(AnswerTime);
                await UnmapAsync(time.Token);
            }
            catch (Exception fault) when (IsTheirs(fault, CancellationToken.None))
            {
                if (_isForever)
                {
                    LogStaysOpen(fault, port);
                }
                else
                {
                    LogNotClosed(fault);
                }
            }
            _stop.Dispose();
        }

        private async Task RenewAsync()
        {
            try
            {
                using var timer = new PeriodicTimer(renewEvery);
                while (await timer.WaitForNextTickAsync(_stop.Token))
                {
                    try
                    {
                        var now = await ownAddress(control, _stop.Token);
                        if (!now.Equals(here))
                        {
                            await UnmapAsync(_stop.Token);  // A router does not give a port to a second computer while the first has it
                            here = now;
                        }
                        else if (_isForever)
                        {
                            continue;
                        }
                        if (await MapAsync(_isForever ? 0 : LeaseSeconds, _stop.Token) is { IsDone: false } refused)
                        {
                            LogNoLonger(refused.Answer.Value.Trim(), port);
                        }
                    }
                    catch (Exception fault) when (IsTheirs(fault, _stop.Token))
                    {
                        LogNotRenewed(fault);
                    }
                }
            }
            catch (OperationCanceledException)
            {
                // Closed
            }
        }

        private Task<(bool IsDone, XElement Answer)> UnmapAsync(CancellationToken cancellation) =>
            CallAsync("DeletePortMapping", [("NewRemoteHost", ""), ("NewExternalPort", Number(port)), ("NewProtocol", "UDP")], cancellation);

        private Task<(bool IsDone, XElement Answer)> MapAsync(int seconds, CancellationToken cancellation) => CallAsync("AddPortMapping",
        [
            ("NewRemoteHost", ""), ("NewExternalPort", Number(port)), ("NewProtocol", "UDP"), ("NewInternalPort", Number(port)),
            ("NewInternalClient", here.ToString()), ("NewEnabled", "1"), ("NewPortMappingDescription", "Phylum"), ("NewLeaseDuration", Number(seconds)),
        ], cancellation);

        private async Task<(bool IsDone, XElement Answer)> CallAsync(string action, IReadOnlyList<(string Name, string Value)> arguments, CancellationToken cancellation)
        {
            XNamespace envelope = "http://schemas.xmlsoap.org/soap/envelope/", target = service;
            var call = new XElement(envelope + "Envelope", new XAttribute(XNamespace.Xmlns + "s", envelope), new XAttribute(envelope + "encodingStyle", "http://schemas.xmlsoap.org/soap/encoding/"),
                new XElement(envelope + "Body", new XElement(target + action, new XAttribute(XNamespace.Xmlns + "u", target), arguments.Select(argument => new XElement(argument.Name, argument.Value)))));
            using var request = new HttpRequestMessage(HttpMethod.Post, control) { Content = new StringContent("<?xml version=\"1.0\"?>\r\n" + call.ToString(SaveOptions.DisableFormatting), Encoding.UTF8, "text/xml") };
            request.Headers.Add("SOAPAction", $"\"{service}#{action}\"");
            using var response = await http.SendAsync(request, cancellation);
            var text = await response.Content.ReadAsStringAsync(cancellation);
            try
            {
                return (response.IsSuccessStatusCode, Read(text));
            }
            catch (XmlException)
            {
                return (response.IsSuccessStatusCode, new XElement("unreadable"));  // It has done what we asked, or not, all the same
            }
        }

        private static string Number(int value) => value.ToString(CultureInfo.InvariantCulture);

        [LoggerMessage(LogLevel.Warning, "The router no longer leads port {Port} to this computer: {Answer}")]
        private partial void LogNoLonger(string answer, int port);

        [LoggerMessage(LogLevel.Information, "The router did not tell its address")]
        private partial void LogNoAddress(Exception fault);

        [LoggerMessage(LogLevel.Information, "The router said no: {Answer}")]
        private partial void LogRefused(string answer);

        [LoggerMessage(LogLevel.Warning, "The router did not close the port. It does so by itself within the hour")]
        private partial void LogNotClosed(Exception fault);

        [LoggerMessage(LogLevel.Warning, "The router did not close UDP port {Port} and will not do it by itself. It closes the next time that the server is opened and closed, or by hand in the router's settings")]
        private partial void LogStaysOpen(Exception fault, int port);

        [LoggerMessage(LogLevel.Warning, "The router did not renew the port")]
        private partial void LogNotRenewed(Exception fault);
    }
}
