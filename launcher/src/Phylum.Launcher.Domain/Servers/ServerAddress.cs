using System.Diagnostics.CodeAnalysis;
using System.Globalization;
using System.Security.Cryptography;
using Phylum.Launcher.Domain.Friends;

namespace Phylum.Launcher.Domain.Servers;

/// <summary>
/// Where a server is that is always on, and how to know that it really is that one. Unlike an <see cref="Invitation"/> it is no
/// secret, works for everybody and does not end. Such as <c>phylum://play.example.com/k3f…</c>.
/// </summary>
public sealed record ServerAddress
{
    public const int UsualPort = 42200;

    private const string Start = "phylum://";
    private const int CheckLength = 2, LongestText = 320;

    private ServerAddress(string host, int port, KeyFingerprint key) => (Host, Port, Key) = (host, port, key);

    /// <summary>A domain or an IP address.</summary>
    public string Host { get; }

    public int Port { get; }

    public KeyFingerprint Key { get; }

    public static bool TryCreate(string? host, int port, KeyFingerprint key, [NotNullWhen(true)] out ServerAddress? address)
    {
        address = port is > 0 and <= ushort.MaxValue && Uri.CheckHostName(host) is UriHostNameType.Dns or UriHostNameType.IPv4 or UriHostNameType.IPv6
            ? new ServerAddress(host!.ToLowerInvariant(), port, key)
            : null;
        return address is not null;
    }

    /// <summary>Reads an address as somebody pasted it. False if a part is missing or wrong.</summary>
    public static bool TryRead(string? text, [NotNullWhen(true)] out ServerAddress? address)
    {
        address = null;
        var clean = PlainLetters.Clean(text).TrimEnd('/');
        if (clean.Length > LongestText || !clean.StartsWith(Start, StringComparison.Ordinal) || clean[Start.Length..].Split('/') is not [var place, var letters]
            || PlainLetters.Read(letters) is not { Length: KeyFingerprint.Length + CheckLength } bytes || !KeyFingerprint.TryRead(bytes.AsSpan(..KeyFingerprint.Length), out var key)
            || !CheckOf(key).SequenceEqual(bytes.AsSpan(KeyFingerprint.Length..)))
        {
            return false;
        }
        var port = UsualPort;
        // An IPv6 address has colons of its own, so it stands in brackets
        if (place.LastIndexOf(':') is >= 0 and var colon && colon > place.LastIndexOf(']'))
        {
            if (!int.TryParse(place.AsSpan(colon + 1), NumberStyles.None, CultureInfo.InvariantCulture, out port))
            {
                return false;
            }
            place = place[..colon];
        }
        return TryCreate(place.Trim('[', ']'), port, key, out address);
    }

    public override string ToString()
    {
        var host = Host.Contains(':', StringComparison.Ordinal) ? $"[{Host}]" : Host;
        var port = Port == UsualPort ? "" : string.Create(CultureInfo.InvariantCulture, $":{Port}");
        return $"{Start}{host}{port}/{PlainLetters.Write([.. Key.Value, .. CheckOf(Key)])}";
    }

    /// <summary>So that a letter typed wrong is noticed here, and not taken for another server in this one's place.</summary>
    private static ReadOnlySpan<byte> CheckOf(KeyFingerprint key) => SHA256.HashData(key.Value).AsSpan(..CheckLength);
}
