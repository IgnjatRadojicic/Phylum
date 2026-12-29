using Microsoft.AspNetCore.Authorization;
using Microsoft.AspNetCore.Identity;
using Microsoft.AspNetCore.Mvc;
using Microsoft.AspNetCore.Mvc.RazorPages;
using Phylum.Panel.Accounts;

namespace Phylum.Panel.Pages;

/// <summary>The second step. Only for whoever has just given the right password.</summary>
[AllowAnonymous]
internal sealed class SignInCodeModel(SignInManager<PanelUser> signIn, DiaryKeeper diary) : PageModel
{
    public bool IsWrong { get; private set; }

    public async Task<IActionResult> OnGetAsync() => await signIn.GetTwoFactorAuthenticationUserAsync() is null ? Redirect("/signin") : Page();

    public async Task<IActionResult> OnPostAsync(string? code)
    {
        if (await signIn.GetTwoFactorAuthenticationUserAsync() is not { } user)
        {
            return Redirect("/signin");
        }
        var typed = string.Concat((code ?? "").Where(char.IsAsciiLetterOrDigit));
        var isFromPhone = typed.Length == 6 && typed.All(char.IsAsciiDigit);
        var done = isFromPhone
            ? await signIn.TwoFactorAuthenticatorSignInAsync(typed, isPersistent: false, rememberClient: false)
            : await signIn.TwoFactorRecoveryCodeSignInAsync(Emergency(typed));
        if (!done.Succeeded)
        {
            IsWrong = true;
            return Page();
        }
        await diary.WriteAsync(user.UserName!, isFromPhone ? "signed in" : "signed in with an emergency code");
        return Redirect("/");
    }

    /// <summary>They are stored with a line in the middle.</summary>
    private static string Emergency(string typed) => typed.Length == 10 ? $"{typed[..5]}-{typed[5..]}".ToUpperInvariant() : typed;
}
