using System.Globalization;
using Microsoft.AspNetCore.Authentication;
using Microsoft.AspNetCore.Authentication.Cookies;
using Microsoft.AspNetCore.Identity;

namespace Phylum.Panel.Accounts;

/// <summary>
/// Looks at each request whether the cookie still counts. Identity's own does so only now and then, and forgets thereby that somebody has given
/// the phone's code too, which would sign them out.
/// </summary>
internal static class SessionGuard
{
    /// <summary>An open page asks every few seconds, so without an end a session would last for ever.</summary>
    public static readonly TimeSpan Longest = TimeSpan.FromHours(24);

    private const string BeganAt = "phylum.began";

    public static Task BeginAsync(CookieSigningInContext context)
    {
        context.Properties.Items[BeganAt] = ClockOf(context.HttpContext).GetUtcNow().ToUnixTimeSeconds().ToString(CultureInfo.InvariantCulture);
        return Task.CompletedTask;
    }

    public static async Task CheckAsync(CookieValidatePrincipalContext context)
    {
        var signIn = context.HttpContext.RequestServices.GetRequiredService<SignInManager<PanelUser>>();
        // The stamp changes when somebody signs out, and an account that was removed has none
        if (IsTooLong(context) || await signIn.ValidateSecurityStampAsync(context.Principal) is null)
        {
            context.RejectPrincipal();
            await context.HttpContext.SignOutAsync(IdentityConstants.ApplicationScheme);
        }
    }

    private static bool IsTooLong(CookieValidatePrincipalContext context) =>
        !context.Properties.Items.TryGetValue(BeganAt, out var text) || !long.TryParse(text, NumberStyles.None, CultureInfo.InvariantCulture, out var began)
        || ClockOf(context.HttpContext).GetUtcNow() - DateTimeOffset.FromUnixTimeSeconds(began) > Longest;

    private static TimeProvider ClockOf(HttpContext context) => context.RequestServices.GetRequiredService<TimeProvider>();
}
