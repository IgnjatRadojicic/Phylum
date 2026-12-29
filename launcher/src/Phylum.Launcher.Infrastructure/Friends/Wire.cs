using System.Buffers.Binary;
using System.Net;
using System.Text.Json;
using System.Text.Json.Serialization;
using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Infrastructure.Friends;

internal enum MessageKind : byte
{
    /// <summary>The friend: who I am, and the code's secret.</summary>
    Hello = 1,

    /// <summary>The host: come in, or why not.</summary>
    Answer = 2,

    /// <summary>A player's progress. Empty for one who has none yet.</summary>
    Save = 3,

    /// <summary>What you sent is stored here. With its hash (<see cref="KnownSaves.HashOf"/>), so that a late answer is not taken for the next one.</summary>
    Kept = 4,

    /// <summary>The friend: my game wants to sign in.</summary>
    TicketPlease = 5,
    Ticket = 6,

    /// <summary>The friend: my game is closed.</summary>
    Leaving = 7,

    /// <summary>The host: that was all, goodbye.</summary>
    Bye = 8,

    /// <summary>How one changed hero looks. Before the save that names it, and only if the other side does not have it.</summary>
    Look = 9,
}

internal enum AnswerKind
{
    Welcome,
    OldCode,
    No,
    Full,
    OtherVersion,

    /// <summary>They came without a code, and are not in the list of friends, or not any more.</summary>
    NotAFriend,
}

/// <param name="Version">Of these messages. The connection itself has one as well.</param>
/// <param name="Save">The hash of the progress as the friend has it (<see cref="KnownSaves.HashOf"/>). None: whatever the host has, the friend's counts.</param>
/// <param name="Last">The hash of what this host sent last, if nothing has changed since. The host may have a newer one.</param>
/// <param name="Looks">The looks that the friend has for this progress, as <see cref="Wire.Pack"/> writes them.</param>
/// <param name="Places">Where the friend may be reached when they open a server of their own. Not the one on the internet, which the host sees.</param>
internal sealed record Hello(int Version, string? Name, int? Picture, byte[]? Secret, byte[]? Save, byte[]? Last, IReadOnlyList<uint>? Looks = null, IReadOnlyList<string>? Places = null);

/// <param name="NeedsSave">Whether the friend should send theirs now.</param>
/// <param name="Looks">Which of the friend's looks the host does not have, to be sent before the save.</param>
/// <param name="IsFriend">The host has them in the list of friends, so they need no code the next time. Older launchers say and hear nothing of it.</param>
/// <param name="HostName">Only for a friend, as the picture.</param>
internal sealed record Answer(AnswerKind Kind, string? Account = null, int Web = 0, int Redirector = 0, int Quality = 0, IReadOnlyList<int>? Connections = null, bool NeedsSave = false, IReadOnlyList<uint>? Looks = null, bool IsFriend = false, string? HostName = null, int? HostPicture = null);

[JsonSourceGenerationOptions(PropertyNamingPolicy = JsonKnownNamingPolicy.CamelCase, UseStringEnumConverter = true)]
[JsonSerializable(typeof(Hello))]
[JsonSerializable(typeof(Answer))]
internal sealed partial class WireJson : JsonSerializerContext;

/// <summary>The launchers' own talk, on the first stream: a kind, a length, and so many bytes.</summary>
internal sealed class Wire(Stream stream) : IDisposable
{
    /// <summary>One more with every change to the messages, so that two launchers that cannot understand each other say so.</summary>
    public const int Version = 4;  // 3 is the one with several levels at once

    /// <summary>A save with everything in the game has a little over one million bytes.</summary>
    private const int Largest = 8 * 1024 * 1024;

    /// <summary>All but a save. So a stranger who has said hello and nothing else cannot fill our memory.</summary>
    private const int LargestWord = 4 * 1024;

    /// <summary>A player has at most a hundred heroes or so.</summary>
    public const int MostLooks = 150;

    /// <summary>The hero's number, the length of the large picture, and both pictures.</summary>
    private const int LookHead = 8, LargestLook = LookHead + 2 * HeroLook.MaxBytes;

    private readonly SemaphoreSlim _oneAtATime = new(1);

    public void Dispose() => _oneAtATime.Dispose();

    public async Task SendAsync(MessageKind kind, ReadOnlyMemory<byte> content, CancellationToken cancellation)
    {
        var head = new byte[5];
        head[0] = (byte)kind;
        BinaryPrimitives.WriteInt32BigEndian(head.AsSpan(1), content.Length);
        await _oneAtATime.WaitAsync(cancellation);
        try
        {
            await stream.WriteAsync(head, cancellation);
            await stream.WriteAsync(content, cancellation);
        }
        finally
        {
            _oneAtATime.Release();
        }
    }

    public Task SendAsync(Hello hello, CancellationToken cancellation) => SendAsync(MessageKind.Hello, JsonSerializer.SerializeToUtf8Bytes(hello, WireJson.Default.Hello), cancellation);

    public Task SendAsync(Answer answer, CancellationToken cancellation) => SendAsync(MessageKind.Answer, JsonSerializer.SerializeToUtf8Bytes(answer, WireJson.Default.Answer), cancellation);

    public Task SendAsync(HeroLook look, CancellationToken cancellation)
    {
        var content = new byte[LookHead + look.Large.Length + look.Thumb.Length];
        BinaryPrimitives.WriteUInt32BigEndian(content, look.Hero);
        BinaryPrimitives.WriteInt32BigEndian(content.AsSpan(4), look.Large.Length);
        look.Large.CopyTo(content.AsMemory(LookHead));
        look.Thumb.CopyTo(content.AsMemory(LookHead + look.Large.Length));
        return SendAsync(MessageKind.Look, content, cancellation);
    }

    /// <summary>Checks the pictures: they come from another computer, and the game reads them.</summary>
    public static HeroLook ReadLook(byte[] content)
    {
        var length = content.Length > LookHead ? BinaryPrimitives.ReadInt32BigEndian(content.AsSpan(4)) : -1;
        return length > 0 && length < content.Length - LookHead
            && HeroLook.TryCreate(BinaryPrimitives.ReadUInt32BigEndian(content), content[LookHead..(LookHead + length)], content[(LookHead + length)..], out var look)
            ? look : throw new WireException("The other launcher sent a look that is none.");
    }

    /// <summary>One number after the other, or a hundred of them would not fit into a hello.</summary>
    public static IReadOnlyList<uint> Pack(IEnumerable<HeroLookId> looks) => [.. looks.Take(MostLooks).SelectMany(look => (uint[])[look.Hero, look.Number])];

    public static IReadOnlyList<HeroLookId> Unpack(IReadOnlyList<uint>? looks) =>
        [.. (looks ?? []).Chunk(2).Where(pair => pair.Length == 2).Take(MostLooks).Select(pair => new HeroLookId(pair[0], pair[1])).Distinct()];

    /// <summary>Reads places that somebody else has written. Those that are none are left out.</summary>
    public static IReadOnlyList<IPEndPoint> PlacesOf(IReadOnlyList<string>? texts) =>
        [.. (texts ?? []).Take(FriendEntry.MostPlaces).Select(text => IPEndPoint.TryParse(text, out var place) && place.Port >= FirstPort ? place : null).OfType<IPEndPoint>()];

    /// <summary>Those below are for the system's own services, and no launcher takes calls there.</summary>
    private const int FirstPort = 1024;

    private static int LargestOf(MessageKind kind) => kind switch { MessageKind.Save => Largest, MessageKind.Look => LargestLook, _ => LargestWord };

    /// <exception cref="IOException">The other side is gone, or says something that makes no sense.</exception>
    public Task<(MessageKind Kind, byte[] Content)> ReceiveAsync(CancellationToken cancellation) => ReceiveAnyAsync(expected: null, cancellation);

    /// <summary>The next message, which has to be this one.</summary>
    public async Task<byte[]> ReceiveAsync(MessageKind expected, CancellationToken cancellation) => (await ReceiveAnyAsync(expected, cancellation)).Content;

    private async Task<(MessageKind Kind, byte[] Content)> ReceiveAnyAsync(MessageKind? expected, CancellationToken cancellation)
    {
        var head = new byte[5];
        await stream.ReadExactlyAsync(head, cancellation);
        var kind = (MessageKind)head[0];
        var length = BinaryPrimitives.ReadInt32BigEndian(head.AsSpan(1));
        if (!Enum.IsDefined(kind) || length < 0 || length > LargestOf(kind))
        {
            throw new WireException("The other launcher does not make sense.");
        }
        if (expected is not null && kind != expected)
        {
            throw new WireException($"The other launcher sent {kind} in place of {expected}.");  // Before its content: a stranger's could be large
        }
        // In parts: the length alone must not make us take memory for what never comes
        using var content = new MemoryStream();
        var part = new byte[Math.Min(length, 64 * 1024)];
        for (var missing = length; missing > 0;)
        {
            var some = part.AsMemory(..Math.Min(missing, part.Length));
            await stream.ReadExactlyAsync(some, cancellation);
            content.Write(some.Span);
            missing -= some.Length;
        }
        return (kind, content.ToArray());
    }

    public async Task<Hello> ReceiveHelloAsync(CancellationToken cancellation) => Read(await ReceiveAsync(MessageKind.Hello, cancellation), WireJson.Default.Hello);

    public async Task<Answer> ReceiveAnswerAsync(CancellationToken cancellation) => Read(await ReceiveAsync(MessageKind.Answer, cancellation), WireJson.Default.Answer);

    private static T Read<T>(byte[] content, System.Text.Json.Serialization.Metadata.JsonTypeInfo<T> type) where T : class
    {
        try
        {
            return JsonSerializer.Deserialize(content, type) ?? throw new WireException("The other launcher sent nothing.");
        }
        catch (JsonException fault)
        {
            throw new WireException("The other launcher does not make sense.", fault);
        }
    }
}
