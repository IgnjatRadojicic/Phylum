using System.Security.Cryptography;

namespace Phylum.Release;

/// <summary>A private key in a file, closed with a password.</summary>
internal static class KeyFile
{
    public const int ShortestPassword = 12;

    /// <summary>Each guess at the password of a stolen file costs so many rounds.</summary>
    private static readonly PbeParameters Closing = new(PbeEncryptionAlgorithm.Aes256Cbc, HashAlgorithmName.SHA256, 1_000_000);

    /// <returns>The public half.</returns>
    /// <exception cref="IOException">There is a file already. A key is never written over: every launcher out there may trust it.</exception>
    public static string Create(string file, string password)
    {
        using var key = ECDsa.Create(ECCurve.NamedCurves.nistP256);
        Directory.CreateDirectory(Path.GetDirectoryName(Path.GetFullPath(file))!);
        var options = new FileStreamOptions { Mode = FileMode.CreateNew, Access = FileAccess.Write };
        if (!OperatingSystem.IsWindows())
        {
            options.UnixCreateMode = UnixFileMode.UserRead | UnixFileMode.UserWrite;
        }
        using var writer = new StreamWriter(file, options);
        writer.WriteLine(key.ExportEncryptedPkcs8PrivateKeyPem(password, Closing));
        return key.ExportSubjectPublicKeyInfoPem();
    }

    /// <summary>For one whose public half got lost.</summary>
    /// <inheritdoc cref="Open"/>
    public static string PublicOf(string file, string password)
    {
        using var key = Open(file, password);
        return key.ExportSubjectPublicKeyInfoPem();
    }

    /// <exception cref="CryptographicException">The password is wrong.</exception>
    /// <exception cref="ArgumentException">There is no key in it, or none that is closed.</exception>
    public static ECDsa Open(string file, string password)
    {
        var key = ECDsa.Create();
        try
        {
            key.ImportFromEncryptedPem(File.ReadAllText(file), password);
            return key;
        }
        catch
        {
            key.Dispose();
            throw;
        }
    }
}
