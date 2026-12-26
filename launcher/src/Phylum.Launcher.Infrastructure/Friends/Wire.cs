using System.Buffers.Binary;
using System.Text.Json;
using System.Text.Json.Serialization;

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
}

internal enum AnswerKind
{
    Welcome,
    OldCode,
    No,
    Full,
    OtherVersion,
}

/// <param name="Version">Of these messages. The connection itself has one as well.</param>
/// <param name="Save">The hash of the progress as the friend has it (<see cref="KnownSaves.HashOf"/>). None: whatever the host has, the friend's counts.</param>
/// <param name="Last">The hash of what this host sent last, if nothing has changed since. The host may have a newer one.</param>
internal sealed record Hello(int Version, string? Name, int? Picture, byte[]? Secret, byte[]? Save, byte[]? Last);

/// <param name="NeedsSave">Whether the friend should send theirs now.</param>
internal sealed record Answer(AnswerKind Kind, string? Account = null, int Web = 0, int Redirector = 0, int Quality = 0, IReadOnlyList<int>? Connections = null, IReadOnlyList<int>? Levels = null, bool NeedsSave = false);

[JsonSourceGenerationOptions(PropertyNamingPolicy = JsonKnownNamingPolicy.CamelCase, UseStringEnumConverter = true)]
[JsonSerializable(typeof(Hello))]
[JsonSerializable(typeof(Answer))]
internal sealed partial class WireJson : JsonSerializerContext;

/// <summary>The launchers' own talk, on the first stream: a kind, a length, and so many bytes.</summary>
internal sealed class Wire(Stream stream) : IDisposable
{
    /// <summary>One more with every change to the messages, so that two launchers that cannot understand each other say so.</summary>
    public const int Version = 3;

    /// <summary>A save with everything in the game has a little over one million bytes.</summary>
    private const int Largest = 8 * 1024 * 1024;

    /// <summary>All but a save. So a stranger who has said hello and nothing else cannot fill our memory.</summary>
    private const int LargestWord = 4 * 1024;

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
        if (!Enum.IsDefined(kind) || length < 0 || length > (kind == MessageKind.Save ? Largest : LargestWord))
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
