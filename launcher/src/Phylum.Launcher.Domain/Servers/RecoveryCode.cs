using System.Diagnostics.CodeAnalysis;
using System.Security.Cryptography;
using Phylum.Launcher.Domain.Friends;

namespace Phylum.Launcher.Domain.Servers;

/// <summary>
/// Gives a player their account on a server back when their key is lost. It never leaves the player's computer again: a pair of keys follows
/// from it, and with that they sign who they are and whom they are talking to (<see cref="RecoveryProof"/>). So a server that only poses as
/// theirs gets nothing that it could use, and neither does somebody who reads the real one's database.
/// </summary>
public sealed class RecoveryCode
{
    private const int Length = 15, GroupLength = 5;

    private static readonly ECCurve Curve = ECCurve.NamedCurves.nistP256;

    private readonly byte[] _value;

    private RecoveryCode(byte[] value)
    {
        _value = value;
        using var pair = Pair();
        Hash = HashOf(pair.ExportSubjectPublicKeyInfo());
    }

    public static RecoveryCode New() => new(RandomNumberGenerator.GetBytes(Length));

    /// <summary>For the server's database: by it the server knows the public key again that belongs to this code.</summary>
    public string Hash { get; }

    internal static string HashOf(ReadOnlySpan<byte> publicKey) => Convert.ToHexStringLower(SHA256.HashData(publicKey));

    /// <summary>The same for the same code, on every computer.</summary>
    internal ECDsa Pair()
    {
        for (byte attempt = 0; ; ++attempt)
        {
            var number = HKDF.DeriveKey(HashAlgorithmName.SHA256, _value, 32, info: [.. "phylum recovery"u8, attempt]);
            // One number in four billion is too large for a key. Then the next one it is
            if (number.AsSpan(..4).ContainsAnyExcept((byte)0xff))
            {
                return ECDsa.Create(new ECParameters { Curve = Curve, D = number });
            }
        }
    }

    /// <summary>In groups of five, to be written down.</summary>
    public string ToCode() => string.Join('-', PlainLetters.Write(_value).Chunk(GroupLength).Select(group => new string(group)));

    public static bool TryRead(string? text, [NotNullWhen(true)] out RecoveryCode? code)
    {
        var letters = PlainLetters.Clean(text).Replace("-", "", StringComparison.Ordinal);
        code = letters.Length is > 0 and < 100 && PlainLetters.Read(letters) is { Length: Length } value ? new RecoveryCode(value) : null;
        return code is not null;
    }

    /// <summary>Never the code itself, so that it cannot end up in a log.</summary>
    public override string ToString() => "(secret)";
}
