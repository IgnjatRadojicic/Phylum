using System.Buffers.Binary;
using System.Net;
using System.Net.Sockets;
using System.Security.Cryptography;

namespace Phylum.Launcher.Infrastructure.Friends;

/// <summary>
/// Asks a public server from which address our question came (STUN, RFC 8489): the one that the internet sees. The
/// question says nothing about the player. Only asked when the router does not tell.
/// </summary>
internal sealed class PublicAddress
{
    private const uint Cookie = 0x2112A442;
    private const int HeadLength = 20;

    private static readonly TimeSpan Patience = TimeSpan.FromSeconds(1);

    /// <summary>Asked in this order until one answers.</summary>
    internal IReadOnlyList<(string Host, int Port)> Servers { get; init; } = [("stun.cloudflare.com", 3478), ("stun.l.google.com", 19302)];

    public async Task<IPAddress?> FindAsync(CancellationToken cancellation)
    {
        foreach (var (host, port) in Servers)
        {
            try
            {
                using var time = CancellationTokenSource.CreateLinkedTokenSource(cancellation);
                time.CancelAfter(3 * Patience);
                var places = await Dns.GetHostAddressesAsync(host, AddressFamily.InterNetwork, time.Token).WaitAsync(time.Token);  // Without internet it does not listen to the token itself
                if (places.Length > 0 && await AskAsync(new IPEndPoint(places[0], port), time.Token) is { } address)
                {
                    return address;
                }
            }
            catch (Exception fault) when (fault is SocketException || fault is OperationCanceledException && !cancellation.IsCancellationRequested)
            {
                // The next one
            }
        }
        return null;
    }

    private static async Task<IPAddress?> AskAsync(IPEndPoint server, CancellationToken cancellation)
    {
        using var socket = new Socket(AddressFamily.InterNetwork, SocketType.Dgram, ProtocolType.Udp);
        await socket.ConnectAsync(server, cancellation);
        var question = new byte[HeadLength];
        question[1] = 1;  // "Tell me my address"
        BinaryPrimitives.WriteUInt32BigEndian(question.AsSpan(4), Cookie);
        RandomNumberGenerator.Fill(question.AsSpan(8));
        var answer = new byte[512];
        while (true)
        {
            await socket.SendAsync(question, cancellation);
            using var turn = CancellationTokenSource.CreateLinkedTokenSource(cancellation);
            turn.CancelAfter(Patience);
            try
            {
                var length = await socket.ReceiveAsync(answer, turn.Token);
                return Read(answer.AsSpan(0, length), question);
            }
            catch (OperationCanceledException) when (!cancellation.IsCancellationRequested)
            {
                // Lost on the way. Once more
            }
        }
    }

    private static IPAddress? Read(ReadOnlySpan<byte> answer, ReadOnlySpan<byte> question)
    {
        const ushort success = 0x0101, address = 0x0020;
        if (answer.Length < HeadLength || BinaryPrimitives.ReadUInt16BigEndian(answer) != success || !answer[4..HeadLength].SequenceEqual(question[4..]))
        {
            return null;
        }
        for (var rest = answer[HeadLength..]; rest.Length >= 4;)
        {
            var length = BinaryPrimitives.ReadUInt16BigEndian(rest[2..]);
            if (rest.Length < 4 + length)
            {
                return null;
            }
            if (BinaryPrimitives.ReadUInt16BigEndian(rest) == address && length == 8 && rest[5] == 1)
            {
                Span<byte> hidden = stackalloc byte[4];
                BinaryPrimitives.WriteUInt32BigEndian(hidden, BinaryPrimitives.ReadUInt32BigEndian(rest[8..]) ^ Cookie);
                return new IPAddress(hidden);
            }
            rest = rest[Math.Min(rest.Length, 4 + (length + 3) / 4 * 4)..];
        }
        return null;
    }
}
