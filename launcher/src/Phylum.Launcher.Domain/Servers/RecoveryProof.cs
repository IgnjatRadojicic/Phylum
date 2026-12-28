using System.Security.Cryptography;
using Phylum.Launcher.Domain.Friends;

namespace Phylum.Launcher.Domain.Servers;

/// <summary>Shows a server that a player has the recovery code, without telling it. It holds only for this server and this player's key.</summary>
/// <param name="PublicKey">Of the pair that follows from the code.</param>
public sealed record RecoveryProof(byte[] PublicKey, byte[] Signature)
{
    private const int LongestKey = 200;

    public static RecoveryProof Of(RecoveryCode code, KeyFingerprint server, KeyFingerprint player)
    {
        using var pair = code.Pair();
        return new RecoveryProof(pair.ExportSubjectPublicKeyInfo(), pair.SignData(Text(server, player), HashAlgorithmName.SHA256));
    }

    /// <returns>The <see cref="RecoveryCode.Hash"/> of their code, or null if the proof is wrong or was made for another server or player.</returns>
    public string? Check(KeyFingerprint server, KeyFingerprint player)
    {
        if (PublicKey is not { Length: > 0 and <= LongestKey } || Signature is null)
        {
            return null;
        }
        using var pair = ECDsa.Create();
        try
        {
            pair.ImportSubjectPublicKeyInfo(PublicKey, out var length);
            return length == PublicKey.Length && pair.VerifyData(Text(server, player), Signature, HashAlgorithmName.SHA256) ? RecoveryCode.HashOf(PublicKey) : null;
        }
        catch (CryptographicException)
        {
            return null;
        }
    }

    private static byte[] Text(KeyFingerprint server, KeyFingerprint player) => [.. "phylum recovery at"u8, .. server.Value, .. "for"u8, .. player.Value];
}
