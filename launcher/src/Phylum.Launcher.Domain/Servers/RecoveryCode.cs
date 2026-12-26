using System.Diagnostics.CodeAnalysis;
using System.Security.Cryptography;
using Phylum.Launcher.Domain.Friends;

namespace Phylum.Launcher.Domain.Servers;

/// <summary>
/// Gives a player their account on a server back when their key is lost. The server keeps only its hash. A plain, fast hash is enough:
/// unlike a password it is random, and nobody can try 2^120 of them.
/// </summary>
public sealed class RecoveryCode
{
    private const int Length = 15, GroupLength = 5;

    private readonly byte[] _value;

    private RecoveryCode(byte[] value) => _value = value;

    public static RecoveryCode New() => new(RandomNumberGenerator.GetBytes(Length));

    /// <summary>For the server's database.</summary>
    public string Hash => Convert.ToHexStringLower(SHA256.HashData(_value));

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
