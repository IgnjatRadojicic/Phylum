using System.Diagnostics.CodeAnalysis;
using System.Security.Cryptography;

namespace Phylum.Launcher.Domain.Profiles;

/// <summary>
/// Proves that a profile belongs to whoever holds it; the id only says which profile it is. A pair of keys: others may
/// know the public one, the private one never leaves the player's own files.
/// </summary>
public sealed class ProfileKey
{
    private static readonly ECCurve Curve = ECCurve.NamedCurves.nistP256;

    private readonly byte[] _private;
    private readonly byte[] _public;

    private ProfileKey(ECDsa pair) => (_private, _public) = (pair.ExportPkcs8PrivateKey(), pair.ExportSubjectPublicKeyInfo());

    /// <summary>The key that others may know, in the usual form (SubjectPublicKeyInfo).</summary>
    public ReadOnlyMemory<byte> PublicKey => _public;

    public static ProfileKey New()
    {
        using var pair = ECDsa.Create(Curve);
        return new ProfileKey(pair);
    }

    /// <summary>Reads what <see cref="ToArray"/> gave. False if it is anything else.</summary>
    public static bool TryRead(ReadOnlySpan<byte> stored, [NotNullWhen(true)] out ProfileKey? key)
    {
        key = null;
        using var pair = ECDsa.Create();
        try
        {
            pair.ImportPkcs8PrivateKey(stored, out var length);
            if (length != stored.Length || pair.ExportParameters(includePrivateParameters: false).Curve.Oid.Value != Curve.Oid.Value)
            {
                return false;
            }
        }
        catch (CryptographicException)
        {
            return false;
        }
        key = new ProfileKey(pair);
        return true;
    }

    /// <summary>The private key, for the player's own files only (PKCS#8). The public one follows from it.</summary>
    public byte[] ToArray() => [.. _private];

    public bool Matches(ProfileKey other) => _public.AsSpan().SequenceEqual(other._public);

    /// <summary>Never the key itself, so that it cannot end up in a log.</summary>
    public override string ToString() => "(secret)";
}
