using Microsoft.AspNetCore.Authorization;
using Microsoft.AspNetCore.Identity;
using Microsoft.AspNetCore.Mvc;
using Microsoft.AspNetCore.Mvc.RazorPages;
using Microsoft.EntityFrameworkCore;
using Phylum.Panel.Accounts;

namespace Phylum.Panel.Pages;

/// <summary>The very first account. All in one step: there is never one with a password alone.</summary>
[AllowAnonymous]
internal sealed class SetupModel(UserManager<PanelUser> users, IUserStore<PanelUser> store, PanelDb db, SetupCode setup, PhoneCode phone, DiaryKeeper diary) : PageModel
{
    private const int MostEmergencyCodes = 10;

    private static readonly SemaphoreSlim OneAtATime = new(1);

    public string Name { get; private set; } = "";

    public string Typed { get; private set; } = "";

    public string Secret { get; private set; } = "";

    public string Packed => phone.Pack(Secret);

    public string? Problem { get; private set; }

    public IReadOnlyList<string>? EmergencyCodes { get; private set; }

    public async Task<IActionResult> OnGetAsync()
    {
        if (await db.Users.AnyAsync(HttpContext.RequestAborted))
        {
            return Redirect("/signin");
        }
        setup.Show();
        Secret = PhoneCode.New();
        return Page();
    }

    public async Task<IActionResult> OnPostAsync(string? setupCode, string? name, string? password, string? packed, string? phoneCode)
    {
        await OneAtATime.WaitAsync(HttpContext.RequestAborted);
        try
        {
            if (await db.Users.AnyAsync(HttpContext.RequestAborted))
            {
                return Redirect("/signin");
            }
            (Name, Typed) = (name?.Trim() ?? "", setupCode ?? "");
            Secret = phone.Unpack(packed) ?? "";
            if (Secret.Length == 0)
            {
                Secret = PhoneCode.New();
                Problem = "This page was open for too long. Remove Phylum from the app, and look at the new picture with it.";
            }
            else if (!setup.IsRight(setupCode))
            {
                Problem = "That is not the code from the log. After five wrong tries there is a new one in it.";
            }
            else
            {
                Problem = await MakeAsync(password ?? "", phoneCode ?? "");
            }
            return Page();
        }
        finally
        {
            OneAtATime.Release();
        }
    }

    /// <returns>What is wrong, or null.</returns>
    private async Task<string?> MakeAsync(string password, string phoneCode)
    {
        await using var all = await db.Database.BeginTransactionAsync();  // Without the phone's code, none of it counts
        var user = new PanelUser { UserName = Name };
        var made = await users.CreateAsync(user, password);
        if (!made.Succeeded)
        {
            return string.Join(' ', made.Errors.Select(error => error.Description));
        }
        await ((IUserAuthenticatorKeyStore<PanelUser>)store).SetAuthenticatorKeyAsync(user, Secret, CancellationToken.None);
        await users.UpdateAsync(user);
        if (!await users.VerifyTwoFactorTokenAsync(user, users.Options.Tokens.AuthenticatorTokenProvider, string.Concat(phoneCode.Where(char.IsAsciiDigit))))
        {
            return "The six digits are not right. They change every 30 seconds. If it goes on, compare the clocks of your phone and this computer.";
        }
        await users.SetTwoFactorEnabledAsync(user, true);
        var codes = await users.GenerateNewTwoFactorRecoveryCodesAsync(user, MostEmergencyCodes);
        await diary.WriteAsync(Name, "made the first account");
        await all.CommitAsync();
        setup.Use();
        EmergencyCodes = [.. codes!];
        return null;
    }
}
