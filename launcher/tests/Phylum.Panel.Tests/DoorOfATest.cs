using System.Net.Sockets;
using System.Text;
using System.Text.Json;
using Phylum.Server;

namespace Phylum.Panel.Tests;

/// <summary>Takes the panel's orders in the door's place.</summary>
internal sealed class DoorOfATest : IAsyncDisposable
{
    private readonly Socket _socket = new(AddressFamily.Unix, SocketType.Stream, ProtocolType.Unspecified);
    private readonly Task _serving;

    public DoorOfATest(string place)
    {
        _socket.Bind(new UnixDomainSocketEndPoint(place));
        _socket.Listen();
        _serving = ServeAsync();
    }

    /// <summary>The words of each order, with a "|" between them.</summary>
    public List<string> Asked { get; } = [];

    public HostSettings Settings { get; set; } = new("Mine", null, "Whitelist", 16, [], 30, 5000, true, false, 24, 14, new HostChat(5, 2, 250, 20, 10, 5, true, [], 5, 10),
        new Dictionary<string, string>(), new Dictionary<string, IReadOnlyDictionary<string, string>>());

    public async ValueTask DisposeAsync()
    {
        _socket.Dispose();
        await _serving;
    }

    private async Task ServeAsync()
    {
        try
        {
            while (true)
            {
                using var caller = await _socket.AcceptAsync();
                using var reader = new StreamReader(new NetworkStream(caller));
                var order = (await reader.ReadLineAsync())!.Split(DeskTalk.Between);
                var answer = $"done: {order[0]}";
                if (order[0] == DeskTalk.Settings)
                {
                    var wanted = order.Length > 1 ? JsonSerializer.Deserialize(order[1], DeskJson.Default.HostSettings) : null;
                    var isWrong = wanted?.Guests > 16;
                    Settings = isWrong ? Settings : wanted ?? Settings;
                    answer = JsonSerializer.Serialize(new SettingsAnswer(Settings, wanted is not null && !isWrong, isWrong ? ["Guests: 1 to 16"] : []), DeskJson.Default.SettingsAnswer);
                }
                else if (order[0] == DeskTalk.Players)
                {
                    answer = JsonSerializer.Serialize(new PlayersAnswer(true, 1, 1, [new PlayerView("Silver Gecko", "Alpha", true, DateTime.UtcNow, false, null, null, null)], []), DeskJson.Default.PlayersAnswer);
                }
                else if (order[0] == DeskTalk.Earlier)
                {
                    Asked.Add(string.Join('|', order));
                    answer = JsonSerializer.Serialize([new EarlierView(1, DateTime.UtcNow, 9, 70, 2, 3)], DeskJson.Default.IReadOnlyListEarlierView);
                }
                else
                {
                    Asked.Add(string.Join('|', order));
                }
                await caller.SendAsync(Encoding.UTF8.GetBytes(answer + "\n"));
            }
        }
        catch (Exception fault) when (fault is SocketException or ObjectDisposedException)
        {
            // The test is over
        }
    }
}
