using System.Buffers.Binary;
using System.Net;
using System.Text.Json;
using System.Text.Json.Serialization;
using Phylum.Launcher.Application.Friends;
using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Launcher.Domain.Servers;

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

    /// <summary>The host: that was all, goodbye. If they have sent the player away, with the reason.</summary>
    Bye = 8,

    /// <summary>How one changed hero looks. Before the save that names it, and only if the other side does not have it.</summary>
    Look = 9,

    /// <summary>The player: make me a recovery code, I have none. Only on a server with accounts.</summary>
    RecoveryPlease = 10,
    Recovery = 11,

    /// <summary>The player: I have written it down.</summary>
    RecoveryKept = 12,

    /// <summary>The host: these fleets are there. Before the answer, and only if there is more than one.</summary>
    Fleets = 13,

    /// <summary>The player: into this one.</summary>
    Choose = 14,
}

internal enum AnswerKind
{
    Welcome,
    OldCode,
    No,
    Full,
    OtherVersion,

    // As in Refusal
    NotOnList,
    Banned,
    SentAway,
    NameTaken,
    TooManyNew,
    TooManyNewHere,
    WrongRecoveryCode,
    HasAccount,
    NotAFriend,

    /// <summary>No game server runs right now.</summary>
    NotReady,
}

/// <param name="Version">Of these messages. The connection itself has one as well.</param>
/// <param name="Save">The hash of the progress as the friend has it (<see cref="KnownSaves.HashOf"/>). None: whatever the host has, the friend's counts.</param>
/// <param name="Last">The hash of what this host sent last, if nothing has changed since. The host may have a newer one.</param>
/// <param name="Looks">The looks that the friend has for this progress, as <see cref="Wire.Pack"/> writes them.</param>
/// <param name="Recovery">That they have the recovery code of an account that they want back.</param>
/// <param name="Places">Where the friend may be reached when they open a server of their own. Not the one on the internet, which the host sees. None for a server with an address.</param>
/// <param name="ShowsNewItems">Whether their game can show the server's new items. It only decides what they find.</param>
internal sealed record Hello(int Version, string? Name, int? Picture, byte[]? Secret, byte[]? Save, byte[]? Last, IReadOnlyList<uint>? Looks = null, RecoveryProof? Recovery = null, IReadOnlyList<string>? Places = null,
    bool ShowsNewItems = false);

/// <param name="Text">What the host has to say about a no.</param>
/// <param name="StaysHere">Whether the progress belongs to the host's server. Then none is sent, in either direction.</param>
/// <param name="NeedsRecovery">Whether the player has no recovery code there yet.</param>
/// <param name="NeedsSave">Whether the friend should send theirs now.</param>
/// <param name="Looks">Which of the friend's looks the host does not have, to be sent before the save.</param>
/// <param name="IsFriend">The host has them in the list of friends, so they need no code the next time.</param>
/// <param name="HostName">Only for a friend, as the picture.</param>
internal sealed record Answer(AnswerKind Kind, string? Account = null, int Web = 0, int Redirector = 0, int Quality = 0, IReadOnlyList<int>? Connections = null, IReadOnlyList<int>? Levels = null, bool NeedsSave = false, IReadOnlyList<uint>? Looks = null,
    string? Text = null, DateTimeOffset? Until = null, bool StaysHere = false, bool NeedsRecovery = false, bool IsFriend = false, string? HostName = null, int? HostPicture = null);

/// <param name="Last">The one where the player was before, if it is still there.</param>
/// <param name="IsQuestion">Whether they have to choose now. Else it only tells what has changed while they think.</param>
/// <param name="IsAgain">Whether what they chose before was full or gone.</param>
internal sealed record FleetNews(IReadOnlyList<FleetInfo>? Fleets, int? Last, bool IsQuestion, bool IsAgain);

[JsonSourceGenerationOptions(PropertyNamingPolicy = JsonKnownNamingPolicy.CamelCase, UseStringEnumConverter = true)]
[JsonSerializable(typeof(Hello))]
[JsonSerializable(typeof(Answer))]
[JsonSerializable(typeof(FleetNews))]
internal sealed partial class WireJson : JsonSerializerContext;

/// <summary>The launchers' own talk, on the first stream: a kind, a length, and so many bytes.</summary>
internal sealed class Wire(Stream stream) : IDisposable
{
    /// <summary>One more with every change to the messages, so that two launchers that cannot understand each other say so.</summary>
    public const int Version = 8;

    /// <summary>A save with everything in the game has a little over one million bytes.</summary>
    private const int Largest = 8 * 1024 * 1024;

    /// <summary>All but a save. So a stranger who has said hello and nothing else cannot fill our memory.</summary>
    private const int LargestWord = 4 * 1024;

    /// <summary>All fleets, with the names of everybody in them.</summary>
    private const int LargestNews = 64 * 1024;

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

    private static int LargestOf(MessageKind kind) => kind switch { MessageKind.Save => Largest, MessageKind.Look => LargestLook, MessageKind.Fleets => LargestNews, _ => LargestWord };

    /// <exception cref="IOException">The other side is gone, or says something that makes no sense.</exception>
    public Task<(MessageKind Kind, byte[] Content)> ReceiveAsync(CancellationToken cancellation) => ReceiveAnyAsync(expected: null, cancellation);

    /// <summary>The next message, which has to be this one.</summary>
    public async Task<byte[]> ReceiveAsync(MessageKind expected, CancellationToken cancellation) => (await ReceiveAnyAsync(expected, cancellation)).Content;

    /// <summary>The next message, which has to be a short one: a player who is in has no reason to send anything large.</summary>
    public Task<(MessageKind Kind, byte[] Content)> ReceiveWordAsync(CancellationToken cancellation) => ReceiveAnyAsync(expected: null, cancellation, LargestWord);

    private async Task<(MessageKind Kind, byte[] Content)> ReceiveAnyAsync(MessageKind? expected, CancellationToken cancellation, int most = int.MaxValue)
    {
        var head = new byte[5];
        await stream.ReadExactlyAsync(head, cancellation);
        var kind = (MessageKind)head[0];
        var length = BinaryPrimitives.ReadInt32BigEndian(head.AsSpan(1));
        if (!Enum.IsDefined(kind) || length < 0 || length > Math.Min(most, LargestOf(kind)))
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

    public Task SendChoiceAsync(int fleet, CancellationToken cancellation)
    {
        var content = new byte[sizeof(int)];
        BinaryPrimitives.WriteInt32BigEndian(content, fleet);
        return SendAsync(MessageKind.Choose, content, cancellation);
    }

    public static byte[] Pack(FleetNews news) => JsonSerializer.SerializeToUtf8Bytes(news, WireJson.Default.FleetNews);

    public static FleetNews ReadFleets(byte[] content) => Read(content, WireJson.Default.FleetNews);

    public static Answer ReadAnswer(byte[] content) => Read(content, WireJson.Default.Answer);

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
