using System.Diagnostics.CodeAnalysis;
using System.Security.Cryptography;

namespace Phylum.Launcher.Domain.Friends;

/// <summary>
/// Stands for a player's public key where the key itself is too long, such as in an invitation. The first half of its
/// SHA-256: nobody can make a second key for the same one.
/// </summary>
public sealed record KeyFingerprint
{
    public const int Length = 16;

    private readonly byte[] _value;

    private KeyFingerprint(byte[] value) => _value = value;

    public ReadOnlySpan<byte> Value => _value;

    public static KeyFingerprint Of(ReadOnlySpan<byte> publicKey) => new(SHA256.HashData(publicKey)[..Length]);

    public static bool TryRead(ReadOnlySpan<byte> value, [NotNullWhen(true)] out KeyFingerprint? fingerprint)
    {
        fingerprint = value.Length == Length ? new KeyFingerprint(value.ToArray()) : null;
        return fingerprint is not null;
    }

    public bool Equals(KeyFingerprint? other) => other is not null && CryptographicOperations.FixedTimeEquals(_value, other._value);

    public override int GetHashCode() => BitConverter.ToInt32(_value);

    /// <summary>In fours, for players who compare it over the phone.</summary>
    public override string ToString() => string.Join(' ', Convert.ToHexStringLower(_value).Chunk(4).Select(four => new string(four)));
}
