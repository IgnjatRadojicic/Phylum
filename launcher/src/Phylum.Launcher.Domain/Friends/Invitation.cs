using System.Buffers.Binary;
using System.Diagnostics.CodeAnalysis;
using System.Net;
using System.Net.Sockets;
using System.Security.Cryptography;

namespace Phylum.Launcher.Domain.Friends;

/// <summary>
/// What a host sends a friend so that they can join: where the host is, how to know that it really is them, and a secret
/// that lets one friend in once. Whoever has it can ask to join, so it is for a private message only.
/// </summary>
public sealed class Invitation
{
    public const int MostPlaces = 4;

    private const string Start = "phylum-";
    private const byte Version = 1;
    private const int SecretLength = 10, CheckLength = 3;

    /// <summary>No capitals, nothing that a chat takes for formatting, and nothing that looks like something else (0 o, 1 l i).</summary>
    private const string Letters = "abcdefghjkmnpqrstuvwxyz23456789";

    private readonly byte[] _secret;

    private Invitation(IReadOnlyList<IPEndPoint> places, KeyFingerprint host, byte[] secret, DateTimeOffset expires) =>
        (Places, Host, _secret, Expires) = (places, host, secret, expires);

    /// <summary>Where the host may be reached, to be tried in this order.</summary>
    public IReadOnlyList<IPEndPoint> Places { get; }

    public KeyFingerprint Host { get; }

    public ReadOnlySpan<byte> Secret => _secret;

    /// <summary>To the minute.</summary>
    public DateTimeOffset Expires { get; }

    public static Invitation Create(IEnumerable<IPEndPoint> places, KeyFingerprint host, DateTimeOffset expires)
    {
        var some = places.Distinct().Take(MostPlaces).ToArray();
        ArgumentOutOfRangeException.ThrowIfZero(some.Length);
        return new Invitation(some, host, RandomNumberGenerator.GetBytes(SecretLength), DateTimeOffset.FromUnixTimeSeconds(expires.ToUnixTimeSeconds() / 60 * 60));
    }

    public bool HasSecret(ReadOnlySpan<byte> secret) => CryptographicOperations.FixedTimeEquals(_secret, secret);

    /// <summary>The code as the friend gets it.</summary>
    public string ToCode()
    {
        using var content = new MemoryStream();
        content.WriteByte(Version);
        Span<byte> number = stackalloc byte[4];
        BinaryPrimitives.WriteUInt32BigEndian(number, (uint)(Expires.ToUnixTimeSeconds() / 60));
        content.Write(number);
        content.Write(_secret);
        content.Write(Host.Value);
        foreach (var place in Places)
        {
            content.WriteByte(place.AddressFamily == AddressFamily.InterNetworkV6 ? (byte)6 : (byte)4);
            content.Write(place.Address.GetAddressBytes());
            BinaryPrimitives.WriteUInt16BigEndian(number, (ushort)place.Port);
            content.Write(number[..2]);
        }
        var bytes = content.ToArray();
        return Start + Write([.. bytes, .. SHA256.HashData(bytes)[..CheckLength]]);
    }

    /// <summary>Reads a code as somebody pasted it: with spaces, line ends or a sentence's full stop around it. False if a part is missing or wrong.</summary>
    public static bool TryRead(string? text, [NotNullWhen(true)] out Invitation? invitation)
    {
        invitation = null;
        var code = string.Concat((text ?? "").Where(c => !char.IsWhiteSpace(c))).ToLowerInvariant().Trim('.', ',', '"', '\'', '`', '<', '>');
        if (code.Length > 300 || !code.StartsWith(Start, StringComparison.Ordinal) || Read(code[Start.Length..]) is not { } bytes || bytes.Length <= CheckLength)
        {
            return false;
        }
        ReadOnlySpan<byte> content = bytes.AsSpan(..^CheckLength), rest = content;
        const int fixedPart = 1 + 4 + SecretLength + KeyFingerprint.Length;
        if (!SHA256.HashData(content).AsSpan(..CheckLength).SequenceEqual(bytes.AsSpan(^CheckLength..)) || rest.Length <= fixedPart || rest[0] != Version)
        {
            return false;
        }
        var seconds = BinaryPrimitives.ReadUInt32BigEndian(rest[1..]) * 60L;
        if (seconds > DateTimeOffset.MaxValue.ToUnixTimeSeconds())
        {
            return false;
        }
        var expires = DateTimeOffset.FromUnixTimeSeconds(seconds);
        var secret = rest.Slice(5, SecretLength).ToArray();
        if (!KeyFingerprint.TryRead(rest.Slice(5 + SecretLength, KeyFingerprint.Length), out var host))
        {
            return false;
        }
        var places = new List<IPEndPoint>();
        for (rest = rest[fixedPart..]; rest.Length > 0;)
        {
            var length = rest[0] switch { 4 => 4, 6 => 16, _ => 0 };
            if (length == 0 || rest.Length < 1 + length + 2 || places.Count == MostPlaces)
            {
                return false;
            }
            var port = BinaryPrimitives.ReadUInt16BigEndian(rest[(1 + length)..]);
            if (port == 0)
            {
                return false;
            }
            places.Add(new IPEndPoint(new IPAddress(rest.Slice(1, length)), port));
            rest = rest[(1 + length + 2)..];
        }
        invitation = new Invitation(places, host, secret, expires);
        return true;
    }

    /// <summary>Never the code itself, so that it cannot end up in a log.</summary>
    public override string ToString() => "(secret)";

    // As one large number in base 31, with a leading 1 so that zeros in front are not lost
    private static string Write(byte[] bytes)
    {
        var number = new System.Numerics.BigInteger([1, .. bytes], isUnsigned: true, isBigEndian: true);
        var letters = new Stack<char>();
        for (; number > 0; number /= Letters.Length)
        {
            letters.Push(Letters[(int)(number % Letters.Length)]);
        }
        return string.Concat(letters);
    }

    private static byte[]? Read(string letters)
    {
        var number = System.Numerics.BigInteger.Zero;
        foreach (var letter in letters)
        {
            var value = Letters.IndexOf(letter, StringComparison.Ordinal);
            if (value < 0)
            {
                return null;
            }
            number = number * Letters.Length + value;
        }
        var bytes = number.ToByteArray(isUnsigned: true, isBigEndian: true);
        return bytes[0] == 1 ? bytes[1..] : null;
    }
}
