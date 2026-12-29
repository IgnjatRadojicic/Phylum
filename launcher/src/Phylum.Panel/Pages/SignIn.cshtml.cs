using Microsoft.AspNetCore.Authentication;
using Microsoft.AspNetCore.Authorization;
using Microsoft.AspNetCore.Identity;
using Microsoft.AspNetCore.Mvc;
using Microsoft.AspNetCore.Mvc.RazorPages;
using Microsoft.EntityFrameworkCore;
using Phylum.Panel.Accounts;

namespace Phylum.Panel.Pages;

[AllowAnonymous]
internal sealed class SignInModel(SignInManager<PanelUser> signIn, PanelDb db) : PageModel
{
    public string Name { get; private set; } = "";

    public bool IsWrong { get; private set; }

    public async Task<IActionResult> OnGetAsync()
    {
        await HttpContext.SignOutAsync(IdentityConstants.TwoFactorUserIdScheme);
        return await db.Users.AnyAsync(HttpContext.RequestAborted) ? Page() : Redirect("/setup");
    }

    public async Task<IActionResult> OnPostAsync(string? name, string? password)
    {
        Name = name ?? "";
        var user = await signIn.UserManager.FindByNameAsync(Name);
        if (user is null)
        {
            // Takes as long as a wrong password, so nobody learns which names there are
            signIn.UserManager.PasswordHasher.HashPassword(new PanelUser(), password ?? "");
        }
        else if ((await signIn.PasswordSignInAsync(user, password ?? "", isPersistent: false, lockoutOnFailure: true)).RequiresTwoFactor)
        {
            return Redirect("/signin/code");
        }
        IsWrong = true;
        return Page();
    }
}
