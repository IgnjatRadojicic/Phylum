using System.Security.Cryptography;

namespace Phylum.Launcher.Domain.Profiles;

/// <summary>Proves that a profile belongs to whoever holds it. The id only says which profile it is.</summary>
public sealed class ProfileKey
{
    public const int Size = 32;

    private readonly byte[] _bytes;

    private ProfileKey(byte[] bytes) => _bytes = bytes;

    public static ProfileKey New() => new(RandomNumberGenerator.GetBytes(Size));

    public static ProfileKey From(ReadOnlySpan<byte> bytes) => bytes.Length == Size
        ? new ProfileKey(bytes.ToArray())
        : throw new ArgumentException($"A key has {Size} bytes, not {bytes.Length}.", nameof(bytes));

    public byte[] ToArray() => [.. _bytes];

    public bool Matches(ProfileKey other) => CryptographicOperations.FixedTimeEquals(_bytes, other._bytes);

    /// <summary>Never the key itself, so that it cannot end up in a log.</summary>
    public override string ToString() => "(secret)";
}
