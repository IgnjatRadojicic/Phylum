using System.Security.Cryptography;

namespace Phylum.Launcher.Infrastructure.Profiles;

/// <summary>
/// A file that opens with a password only: a first line that tells what it is, a salt, a nonce, a seal, and the content
/// encrypted with AES-GCM. The seal shows a wrong password and any change to the file.
/// </summary>
internal static class LockedFile
{
    private const int SaltSize = 16, NonceSize = 12, SealSize = 16, KeySize = 32;

    /// <summary>Makes each guess at the password slow. Belongs to the "1" in the first line: with another number that changes too.</summary>
    private const int Rounds = 600_000;

    private const int SaltAt = 16, NonceAt = SaltAt + SaltSize, SealAt = NonceAt + NonceSize, BodyAt = SealAt + SealSize;

    private static ReadOnlySpan<byte> Mark => "PHYLUM LOCKED 1\n"u8;

    public static bool IsLocked(ReadOnlySpan<byte> file) => file.StartsWith(Mark);

    public static byte[] Lock(ReadOnlySpan<byte> content, string password)
    {
        var file = new byte[BodyAt + content.Length];
        Mark.CopyTo(file);
        Span<byte> salt = file.AsSpan(SaltAt, SaltSize), nonce = file.AsSpan(NonceAt, NonceSize), seal = file.AsSpan(SealAt, SealSize), body = file.AsSpan(BodyAt);
        RandomNumberGenerator.Fill(salt);
        RandomNumberGenerator.Fill(nonce);
        using var cipher = CipherFor(password, salt);
        cipher.Encrypt(nonce, content, body, seal, Mark);
        return file;
    }

    /// <summary>Null if the password is wrong or the file was changed. Nobody can tell which.</summary>
    public static byte[]? Unlock(byte[] file, string password)
    {
        if (file.Length < BodyAt)
        {
            return null;
        }
        Span<byte> salt = file.AsSpan(SaltAt, SaltSize), nonce = file.AsSpan(NonceAt, NonceSize), seal = file.AsSpan(SealAt, SealSize), body = file.AsSpan(BodyAt);
        var content = new byte[body.Length];
        using var cipher = CipherFor(password, salt);
        try
        {
            cipher.Decrypt(nonce, body, seal, content, Mark);
            return content;
        }
        catch (AuthenticationTagMismatchException)
        {
            return null;
        }
    }

    private static AesGcm CipherFor(string password, ReadOnlySpan<byte> salt)
    {
        var key = Rfc2898DeriveBytes.Pbkdf2(password, salt, Rounds, HashAlgorithmName.SHA256, KeySize);
        try
        {
            return new AesGcm(key, SealSize);
        }
        finally
        {
            CryptographicOperations.ZeroMemory(key);
        }
    }
}
