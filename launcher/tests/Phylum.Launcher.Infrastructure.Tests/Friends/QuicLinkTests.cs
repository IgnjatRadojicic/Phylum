using System.Collections.Concurrent;
using System.Net;
using System.Security.Cryptography;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Launcher.Quic;

namespace Phylum.Launcher.Infrastructure.Tests.Friends;

/// <summary>Real connections on this computer. They need the library from quic.sh.</summary>
public sealed class QuicLinkTests : IAsyncLifetime, IDisposable
{
    private static readonly TimeSpan Patience = TimeSpan.FromSeconds(20);

    private readonly PeerIdentity _host = new(ProfileKey.New().ToArray()), _guest = new(ProfileKey.New().ToArray());
    private readonly CancellationTokenSource _stop = new(Patience);
    private QuicLinkListener _listener = null!;
    private LinkFailure? _failure;

    public Task InitializeAsync()
    {
        _listener = QuicLinkListener.Open(_host, new IPEndPoint(IPAddress.Loopback, 0));
        return Task.CompletedTask;
    }

    public async Task DisposeAsync()
    {
        await _listener.DisposeAsync();
    }

    public void Dispose() => _stop.Dispose();

    private Task<QuicLink?> ConnectAsync(PeerIdentity? expected = null) =>
        QuicLink.ConnectAsync(_guest, new IPEndPoint(IPAddress.Loopback, _listener.Port), SHA256.HashData((expected ?? _host).PublicKey), _stop.Token, (why, _) => _failure = why);

    private async Task<(QuicLink Guest, QuicLink Host)> PairAsync()
    {
        var connecting = ConnectAsync();
        var host = await _listener.AcceptAsync(_stop.Token);
        return ((await connecting)!, host);
    }

    [Fact]
    public async Task Both_sides_know_the_others_key()
    {
        var (guest, host) = await PairAsync();
        await using var closing = guest;
        await using var closingToo = host;

        Assert.Equal(_host.PublicKey, guest.PeerKey);
        Assert.Equal(_guest.PublicKey, host.PeerKey);
        Assert.Equal(IPAddress.Loopback, host.Remote.Address);
    }

    [Fact]
    public async Task The_door_is_asked_whether_the_callers_address_is_known()
    {
        var asked = new List<IPAddress>();
        _listener.IsKnown = from =>
        {
            asked.Add(from);
            return true;
        };
        var (guest, host) = await PairAsync();
        await using var closing = guest;
        await using var closingToo = host;

        Assert.Equal([IPAddress.Loopback], asked);
    }

    [Fact]
    public async Task Who_calls_has_to_show_first_that_the_address_is_theirs()
    {
        var (guest, host) = await PairAsync();
        await using var closing = guest;
        await using var closingToo = host;

        Assert.True(guest.HasShownAddress);
    }

    [Fact]
    public async Task Somebody_else_in_the_hosts_place_is_refused()
    {
        var other = new PeerIdentity(ProfileKey.New().ToArray());

        Assert.Null(await ConnectAsync(expected: other));
        Assert.Equal(LinkFailure.WrongKey, _failure);
    }

    [Fact]
    public async Task Nobody_there_is_no_connection()
    {
        await _listener.DisposeAsync();

        Assert.Null(await ConnectAsync());
        Assert.Contains(_failure, (LinkFailure?[])[LinkFailure.Refused, LinkFailure.NoAnswer]);  // Not every system tells
    }

    [Fact]
    public async Task A_stream_brings_everything_in_order_and_ends()
    {
        var (guest, host) = await PairAsync();
        await using var closing = guest;
        await using var closingToo = host;
        var question = RandomNumberGenerator.GetBytes(3_000_000);

        await using var asking = await guest.OpenStreamAsync(_stop.Token);
        await using var answering = await host.AcceptStreamAsync(_stop.Token);
        var received = new MemoryStream();
        var reading = Task.Run(async () =>
        {
            var buffer = new byte[7_000];
            while (await answering.ReadAsync(buffer, _stop.Token) is > 0 and var length)
            {
                received.Write(buffer, 0, length);
            }
        });
        await asking.WriteAsync(question, _stop.Token);
        asking.EndWriting();
        await reading.WaitAsync(Patience);

        Assert.Equal(question, received.ToArray());
    }

    [Fact]
    public async Task What_has_arrived_can_be_read_after_the_other_side_hung_up()
    {
        var (guest, host) = await PairAsync();
        await using var closing = guest;
        await using var closingToo = host;
        await using var asking = await guest.OpenStreamAsync(_stop.Token);
        await using var answering = await host.AcceptStreamAsync(_stop.Token);
        await answering.WriteAsync(new byte[] { 1, 2, 3 }, _stop.Token);
        await Task.Delay(300);  // Until they are there

        host.Close();
        await guest.Closed.WaitAsync(Patience);
        await Task.Delay(100);

        var last = new byte[3];
        await asking.ReadExactlyAsync(last, _stop.Token);
        Assert.Equal([1, 2, 3], last);
        await Assert.ThrowsAsync<IOException>(async () => await asking.ReadExactlyAsync(last, _stop.Token));  // But nobody said that this was all
    }

    [Fact]
    public async Task A_reader_who_takes_nothing_makes_the_writer_wait()
    {
        var (guest, host) = await PairAsync();
        await using var closing = guest;
        await using var closingToo = host;
        await using var asking = await guest.OpenStreamAsync(_stop.Token);
        await using var answering = await host.AcceptStreamAsync(_stop.Token);
        var bytes = RandomNumberGenerator.GetBytes(20_000_000);

        var writing = asking.WriteAsync(bytes, _stop.Token).AsTask();
        await Task.Delay(500);
        Assert.False(writing.IsCompleted);

        var copy = new byte[bytes.Length];
        await answering.ReadExactlyAsync(copy, _stop.Token);
        await writing.WaitAsync(Patience);
        Assert.Equal(bytes, copy);
    }

    [Fact]
    public async Task Many_streams_at_once_do_not_mix()
    {
        var (guest, host) = await PairAsync();
        await using var closing = guest;
        await using var closingToo = host;
        var serving = Task.Run(async () =>
        {
            for (var i = 0; i < 40; ++i)
            {
                var stream = await host.AcceptStreamAsync(_stop.Token);
                _ = Task.Run(async () =>
                {
                    await using (stream)
                    {
                        var bytes = new byte[50_000];
                        await stream.ReadExactlyAsync(bytes, _stop.Token);
                        await stream.WriteAsync(bytes, _stop.Token);
                    }
                });
            }
        });

        await Task.WhenAll(Enumerable.Range(0, 40).Select(async number =>
        {
            await using var stream = await guest.OpenStreamAsync(_stop.Token);
            var sent = Enumerable.Repeat((byte)number, 50_000).ToArray();
            var received = new byte[sent.Length];
            await stream.WriteAsync(sent, _stop.Token);
            await stream.ReadExactlyAsync(received, _stop.Token);
            Assert.Equal(sent, received);
        }));
        await serving;
    }

    [Fact]
    public async Task Packets_arrive_whole()
    {
        var (guest, host) = await PairAsync();
        await using var closing = guest;
        await using var closingToo = host;
        var arrived = new BlockingCollection<byte[]>();
        host.DatagramReceived = packet => arrived.Add(packet.ToArray());
        await WaitUntilAsync(() => guest.LargestDatagram > 0);

        // RakNet's second try is 1200 bytes with the headers, and has to fit with ours
        var packet = RandomNumberGenerator.GetBytes(1172);
        Assert.True(guest.TrySend([7, 8], packet));

        Assert.True(arrived.TryTake(out var got, Patience));
        Assert.Equal([7, 8, .. packet], got);
        Assert.False(guest.TrySend([], new byte[70_000]));
    }

    [Fact]
    public async Task The_end_is_noticed_on_the_other_side()
    {
        var (guest, host) = await PairAsync();
        await using var closingToo = host;
        var stream = await guest.OpenStreamAsync(_stop.Token);
        await stream.WriteAsync(new byte[] { 1 }, _stop.Token);
        var there = await host.AcceptStreamAsync(_stop.Token);
        Assert.Equal(1, await there.ReadAsync(new byte[10], _stop.Token));

        await guest.DisposeAsync();

        await host.Closed.WaitAsync(Patience);
        await Assert.ThrowsAnyAsync<IOException>(async () => await host.OpenStreamAsync(_stop.Token));
        Assert.False(host.TrySend([], new byte[10]));
    }

    private async Task WaitUntilAsync(Func<bool> isSo)
    {
        while (!isSo())
        {
            await Task.Delay(10, _stop.Token);
        }
    }
}
