using System.Diagnostics.CodeAnalysis;
using System.Globalization;
using System.Security.Cryptography;
using Phylum.Launcher.Domain.Friends;

namespace Phylum.Launcher.Domain.Servers;

/// <summary>
/// Where a server is that is always on, such as <c>play.example.com</c>. Unlike an <see cref="Invitation"/> it is no secret, works for
/// everybody and does not end. It can also say which key the server has, as <c>phylum://play.example.com/k3f…</c>, for whoever does not
/// want to take the first answer on trust.
/// </summary>
public sealed record ServerAddress
{
    public const int UsualPort = 42200;

    private const string Start = "phylum://";
    private const int CheckLength = 2, LongestText = 320;

    private ServerAddress(string host, int port, KeyFingerprint? key) => (Host, Port, Key) = (host, port, key);

    /// <summary>A domain or an IP address.</summary>
    public string Host { get; }

    public int Port { get; }

    /// <summary>Null if the address does not say it. Then the key that answered there first counts.</summary>
    public KeyFingerprint? Key { get; }

    public static bool TryCreate(string? host, int port, KeyFingerprint? key, [NotNullWhen(true)] out ServerAddress? address)
    {
        address = port is > 0 and <= ushort.MaxValue && Uri.CheckHostName(host) is UriHostNameType.Dns or UriHostNameType.IPv4 or UriHostNameType.IPv6
            ? new ServerAddress(host!.ToLowerInvariant(), port, key)
            : null;
        return address is not null;
    }

    /// <summary>Reads an address as somebody typed or pasted it. False if it is none, or a part is wrong.</summary>
    public static bool TryRead(string? text, [NotNullWhen(true)] out ServerAddress? address)
    {
        address = null;
        var clean = (text ?? "").Trim().Trim('.', ',', '"', '\'', '`', '<', '>').TrimEnd('/').ToLowerInvariant();
        if (clean.StartsWith(Start, StringComparison.Ordinal))
        {
            clean = clean[Start.Length..];
        }
        if (clean.Length is 0 or > LongestText)
        {
            return false;
        }
        KeyFingerprint? key = null;
        var parts = clean.Split('/');
        if (parts.Length > 2 || parts is [_, var letters] && !TryReadKey(letters, out key))
        {
            return false;
        }
        var (place, port) = (parts[0], UsualPort);
        // An IPv6 address has colons of its own, so it stands in brackets
        if (place.LastIndexOf(':') is >= 0 and var colon && colon > place.LastIndexOf(']'))
        {
            if (!int.TryParse(place.AsSpan(colon + 1), NumberStyles.None, CultureInfo.InvariantCulture, out port))
            {
                return false;
            }
            place = place[..colon];
        }
        // One word alone is no server, but half a code or a typing mistake
        return place.AsSpan().IndexOfAny('.', ':') >= 0 && TryCreate(place.Trim('[', ']'), port, key, out address);
    }

    /// <summary>The short form if it says no key.</summary>
    public override string ToString()
    {
        var host = Host.Contains(':', StringComparison.Ordinal) ? $"[{Host}]" : Host;
        var place = Port == UsualPort ? host : string.Create(CultureInfo.InvariantCulture, $"{host}:{Port}");
        return Key is null ? place : $"{Start}{place}/{PlainLetters.Write([.. Key.Value, .. CheckOf(Key)])}";
    }

    private static bool TryReadKey(string letters, out KeyFingerprint? key)
    {
        key = null;
        return PlainLetters.Read(letters) is { Length: KeyFingerprint.Length + CheckLength } bytes && KeyFingerprint.TryRead(bytes.AsSpan(..KeyFingerprint.Length), out key)
            && CheckOf(key).SequenceEqual(bytes.AsSpan(KeyFingerprint.Length..));
    }

    /// <summary>So that a letter typed wrong is noticed here, and not taken for another server in this one's place.</summary>
    private static ReadOnlySpan<byte> CheckOf(KeyFingerprint key) => SHA256.HashData(key.Value).AsSpan(..CheckLength);
}
