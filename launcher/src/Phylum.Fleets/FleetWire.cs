using System.Buffers.Binary;
using System.Net;
using System.Net.Sockets;
using System.Text;
using System.Text.Json;
using System.Text.Json.Serialization.Metadata;
using System.Threading.Channels;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Fleets;

/// <summary>
/// The talk between the door and one fleet: a length, a kind, and so many bytes. It goes through a socket that is a file, so only programs that
/// were given that file can take part.
/// </summary>
internal sealed class FleetWire : IAsyncDisposable
{
    /// <summary>One more with every change to the messages.</summary>
    public const int Version = 4;

    /// <summary>The first byte of a connection: the fleet's talk, or one connection of a guest with its token.</summary>
    public const byte Talk = (byte)'T', GuestConnection = (byte)'G';

    public const int TokenLength = 16;

    /// <summary>With one save. Nobody can edit so many heroes within seconds.</summary>
    public const int MostNewLooks = 20;

    /// <summary>A fleet may have been broken into, so what it says is not trusted to be short.</summary>
    private const int Longest = 64 * 1024;

    /// <summary>
    /// A save with everything in the game has a little over one million bytes. The door stores nothing above this either: it could not hand it
    /// to a fleet again.
    /// </summary>
    public const int LargestSave = 3 * 1024 * 1024;

    /// <summary>With whose it is.</summary>
    private const int LongestSave = LargestSave + 1024;

    /// <summary>The hero's number and the length of the large picture.</summary>
    private const int LookHead = 8;

    private const int LongestLook = 1024 + LookHead + 2 * HeroLook.MaxBytes;

    /// <summary>Four bytes of address, the port's place, the flow.</summary>
    private const int PacketHeadLength = 6;

    /// <summary>A packet may get lost, an order may not. So packets are dropped once so much waits.</summary>
    private const int MostWaiting = 2048;

    private readonly Socket _socket;
    private readonly NetworkStream _stream;
    private readonly Channel<byte[]> _outgoing = Channel.CreateUnbounded<byte[]>(new UnboundedChannelOptions { SingleReader = true });
    private readonly CancellationTokenSource _stop = new();
    private readonly Task _writing;
    private int _waiting;

    public FleetWire(Socket socket)
    {
        (_socket, _stream) = (socket, new NetworkStream(socket, ownsSocket: true));
        _writing = WriteAsync();
    }

    public void Send<T>(FleetMessage kind, T content, JsonTypeInfo<T> type) => Send(kind, JsonSerializer.SerializeToUtf8Bytes(content, type));

    public void SendPacket(IPAddress guest, byte port, byte flow, ReadOnlySpan<byte> packet)
    {
        if (Volatile.Read(ref _waiting) > MostWaiting)
        {
            return;
        }
        var content = new byte[PacketHeadLength + packet.Length];
        guest.TryWriteBytes(content, out _);
        (content[4], content[5]) = (port, flow);
        packet.CopyTo(content.AsSpan(PacketHeadLength));
        Send(FleetMessage.Packet, content);
    }

    /// <param name="content">Empty for a player who has none yet.</param>
    public void SendSave(SaveKey save, ReadOnlySpan<byte> content) => Send(FleetMessage.Save, [.. HeadOf(save), .. content]);

    public void SendLook(SaveKey save, HeroLook look)
    {
        var numbers = new byte[LookHead];
        BinaryPrimitives.WriteUInt32BigEndian(numbers, look.Hero);
        BinaryPrimitives.WriteInt32BigEndian(numbers.AsSpan(4), look.Large.Length);
        Send(FleetMessage.Look, [.. HeadOf(save), .. numbers, .. look.Large.Span, .. look.Thumb.Span]);
    }

    public void SendNotice(string text) => Send(FleetMessage.Notice, Encoding.UTF8.GetBytes(text));

    /// <exception cref="IOException">It is none.</exception>
    public static (SaveKey Save, byte[] Content) ReadSave(byte[] message)
    {
        var (save, start) = ReadHead(message);
        return (save, message[start..]);
    }

    /// <summary>Checks the pictures: the game reads them.</summary>
    /// <exception cref="IOException">It is none.</exception>
    public static (SaveKey Save, HeroLook Look) ReadLook(byte[] message)
    {
        var (save, start) = ReadHead(message);
        var content = message.AsSpan(start);
        var length = content.Length > LookHead ? BinaryPrimitives.ReadInt32BigEndian(content[4..]) : -1;
        return length > 0 && length < content.Length - LookHead
            && HeroLook.TryCreate(BinaryPrimitives.ReadUInt32BigEndian(content), content.Slice(LookHead, length).ToArray(), content[(LookHead + length)..].ToArray(), out var look)
            ? (save, look) : throw new IOException("A look that is none.");
    }

    /// <summary>Whose it is: the length of the save's name, and the name.</summary>
    private static byte[] HeadOf(SaveKey save) => [(byte)save.Value.Length, .. Encoding.ASCII.GetBytes(save.Value)];

    private static (SaveKey Save, int Length) ReadHead(byte[] message) =>
        message.Length > 0 && message.Length > message[0] && SaveKey.TryCreate(Encoding.ASCII.GetString(message, 1, message[0]), out var save)
            ? (save, 1 + message[0]) : throw new IOException("Progress of nobody.");

    /// <exception cref="IOException">The other side is gone, or says something that cannot be right.</exception>
    public Task<(FleetMessage Kind, byte[] Content)> ReceiveAsync(CancellationToken cancellation) => ReceiveAnyAsync(null, cancellation);

    private async Task<(FleetMessage Kind, byte[] Content)> ReceiveAnyAsync(FleetMessage? expected, CancellationToken cancellation)
    {
        var head = new byte[5];
        await _stream.ReadExactlyAsync(head, cancellation);
        var length = BinaryPrimitives.ReadInt32BigEndian(head);
        if (expected is not null && (FleetMessage)head[4] != expected)
        {
            throw new IOException($"{(FleetMessage)head[4]} in place of {expected}.");  // Before its content: whoever has not said hello could claim a large one
        }
        if (length < 0 || length > (FleetMessage)head[4] switch { FleetMessage.Save => LongestSave, FleetMessage.Look => LongestLook, _ => Longest })
        {
            throw new IOException($"A message of {length} bytes.");
        }
        var content = new byte[length];
        await _stream.ReadExactlyAsync(content, cancellation);
        return ((FleetMessage)head[4], content);
    }

    /// <exception cref="IOException">As above, or it is another message.</exception>
    public async Task<T> ReceiveAsync<T>(FleetMessage expected, JsonTypeInfo<T> type, CancellationToken cancellation)
        => Read((await ReceiveAnyAsync(expected, cancellation)).Content, type);

    public static T Read<T>(byte[] content, JsonTypeInfo<T> type)
    {
        try
        {
            return JsonSerializer.Deserialize(content, type) ?? throw new IOException("An empty message.");
        }
        catch (JsonException fault)
        {
            throw new IOException("A message that is none.", fault);
        }
    }

    public static bool TryReadPacket(byte[] content, out IPAddress guest, out byte port, out byte flow, out ReadOnlySpan<byte> packet)
    {
        var isOne = content.Length > PacketHeadLength;
        guest = isOne ? new IPAddress(content.AsSpan(..4)) : IPAddress.None;
        (port, flow) = isOne ? (content[4], content[5]) : default;
        packet = isOne ? content.AsSpan(PacketHeadLength) : default;
        return isOne;
    }

    /// <summary>Everything that waits is sent first, if the other side still reads.</summary>
    public async ValueTask DisposeAsync()
    {
        _outgoing.Writer.TryComplete();
        await Task.WhenAny(_writing, Task.Delay(TimeSpan.FromSeconds(2)));
        await _stop.CancelAsync();
        await _stream.DisposeAsync();
        await _writing;
        _stop.Dispose();
    }

    private void Send(FleetMessage kind, byte[] content)
    {
        var message = new byte[5 + content.Length];
        BinaryPrimitives.WriteInt32BigEndian(message, content.Length);
        message[4] = (byte)kind;
        content.CopyTo(message, 5);
        Interlocked.Increment(ref _waiting);
        _outgoing.Writer.TryWrite(message);
    }

    private async Task WriteAsync()
    {
        try
        {
            await foreach (var message in _outgoing.Reader.ReadAllAsync(_stop.Token))
            {
                Interlocked.Decrement(ref _waiting);
                await _stream.WriteAsync(message, _stop.Token);
            }
        }
        catch (Exception fault) when (fault is IOException or SocketException or OperationCanceledException or ObjectDisposedException)
        {
            _socket.Close();  // Whoever reads hears of it
        }
    }
}
