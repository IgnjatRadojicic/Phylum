using System.Security.Cryptography;
using System.Security.Cryptography.X509Certificates;

namespace Phylum.Launcher.Quic;

/// <summary>
/// A player's pair of keys in the form a connection needs. The certificate says nothing: not who made it, no name, and no
/// real date. Only the key in it counts.
/// </summary>
public sealed class PeerIdentity
{
    private static readonly DateTimeOffset Always = new(2020, 1, 1, 0, 0, 0, TimeSpan.Zero);

    /// <param name="privateKey">PKCS#8, as <c>ProfileKey.ToArray</c> gives it.</param>
    public PeerIdentity(ReadOnlySpan<byte> privateKey)
    {
        using var pair = ECDsa.Create();
        pair.ImportPkcs8PrivateKey(privateKey, out _);
        var request = new CertificateRequest("CN=phylum", pair, HashAlgorithmName.SHA256);
        using var certificate = request.CreateSelfSigned(Always, Always.AddYears(100));
        Pkcs12 = certificate.Export(X509ContentType.Pkcs12);
        PublicKey = pair.ExportSubjectPublicKeyInfo();
    }

    /// <summary>With the private key, so it stays in memory.</summary>
    internal byte[] Pkcs12 { get; }

    public byte[] PublicKey { get; }
}
