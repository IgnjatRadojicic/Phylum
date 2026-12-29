using System.Buffers.Binary;
using System.Globalization;
using System.Security.Cryptography;
using Microsoft.AspNetCore.DataProtection;
using QRCoder;

namespace Phylum.Panel.Accounts;

/// <summary>The secret that an app on the phone makes its codes from.</summary>
internal sealed class PhoneCode(IDataProtectionProvider protection)
{
    private const string Base32 = "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567";

    private readonly ITimeLimitedDataProtector _protector = protection.CreateProtector("Phylum.Panel.PhoneCode").ToTimeLimitedDataProtector();

    /// <summary>160 bits, as the standard wants it.</summary>
    public static string New() => RandomNumberGenerator.GetString(Base32, 32);

    /// <summary>For the form: it comes back with the first code, and until then nothing is stored.</summary>
    public string Pack(string secret) => _protector.Protect(secret, TimeSpan.FromMinutes(30));

    /// <returns>Null if it is none of ours, or too old.</returns>
    public string? Unpack(string? packed)
    {
        try
        {
            return packed is null ? null : _protector.Unprotect(packed);
        }
        catch (CryptographicException)
        {
            return null;
        }
    }

    /// <summary>
    /// Which half minute a code belongs to (RFC 6238). Identity says only that a code is right, and takes it again as long as it is. With this,
    /// somebody who has seen one cannot use it after its owner.
    /// </summary>
    /// <returns>Null if it belongs to none that Identity would take.</returns>
    public static long? StepOf(string secret, string code)
    {
        const int near = 2;  // As many as Identity takes, for clocks that are not quite right
        var now = DateTimeOffset.UtcNow.ToUnixTimeSeconds() / 30;  // The same clock as Identity's
        for (var step = now + near; step >= now - near; --step)
        {
            if (CodeAt(secret, step) == code)
            {
                return step;
            }
        }
        return null;
    }

    private static string CodeAt(string secret, long step)
    {
        var key = secret.Chunk(8).SelectMany(letters =>
        {
            var bits = letters.Aggregate(0L, (sum, letter) => sum << 5 | (long)Base32.IndexOf(letter, StringComparison.Ordinal));
            return Enumerable.Range(0, 5).Select(i => (byte)(bits >> (32 - 8 * i)));
        }).ToArray();
        var time = new byte[8];
        BinaryPrimitives.WriteInt64BigEndian(time, step);
#pragma warning disable CA5350  // The standard for these codes, and all apps have only this one
        var hash = HMACSHA1.HashData(key, time);
#pragma warning restore CA5350
        var number = BinaryPrimitives.ReadInt32BigEndian(hash.AsSpan(hash[^1] & 15)) & int.MaxValue;
        return (number % 1_000_000).ToString("D6", CultureInfo.InvariantCulture);
    }

    /// <summary>As a picture for the app to look at.</summary>
    public static string PictureOf(string secret)
    {
        using var maker = new QRCodeGenerator();
        using var data = maker.CreateQrCode($"otpauth://totp/Phylum%20Panel?secret={secret}&issuer=Phylum&digits=6", QRCodeGenerator.ECCLevel.M);
        using var picture = new PngByteQRCode(data);
        return "data:image/png;base64," + Convert.ToBase64String(picture.GetGraphic(6));
    }

    /// <summary>For typing it in.</summary>
    public static string InGroups(string secret) => string.Join(' ', secret.Chunk(4).Select(part => new string(part)));
}
