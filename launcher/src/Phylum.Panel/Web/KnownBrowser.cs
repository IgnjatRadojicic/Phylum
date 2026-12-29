using System.Security.Cryptography;
using Microsoft.AspNetCore.DataProtection;

namespace Phylum.Panel.Web;

/// <summary>
/// A browser that somebody has signed in with before. It lets nobody in, but it has tries of its own: a crowd of strangers that uses up all the others
/// cannot keep the host out.
/// </summary>
internal sealed class KnownBrowser(IDataProtectionProvider protection)
{
    private const string Cookie = "phylum-panel-known";

    private static readonly TimeSpan GoodFor = TimeSpan.FromDays(90);

    private readonly ITimeLimitedDataProtector _protector = protection.CreateProtector("Phylum.Panel.KnownBrowser").ToTimeLimitedDataProtector();

    public void Remember(HttpContext context, string account) => context.Response.Cookies.Append(Cookie, _protector.Protect($"{Guid.NewGuid():N} {account.ToUpperInvariant()}", GoodFor),
        new CookieOptions { HttpOnly = true, Secure = context.Request.IsHttps, SameSite = SameSiteMode.Strict, MaxAge = GoodFor, IsEssential = true });

    /// <returns>Which browser it is, or null if nobody has signed in there under this name.</returns>
    public string? Find(HttpContext context, string account)
    {
        try
        {
            return context.Request.Cookies[Cookie] is { } cookie && _protector.Unprotect(cookie).Split(' ', 2) is [var browser, var name] && name.Equals(account.Trim(), StringComparison.OrdinalIgnoreCase) ? browser : null;
        }
        catch (CryptographicException)
        {
            return null;
        }
    }
}
