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
