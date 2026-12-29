using Microsoft.AspNetCore.Identity;
using Phylum.Panel.Accounts;

namespace Phylum.Panel.Api;

/// <param name="Stage">What the page has to show: "setup", "signin", "code" or "in".</param>
internal sealed record Me(string Stage, string? Name = null);

/// <param name="Packed">The secret, sealed. It comes back with the first code, and until then nothing is stored.</param>
internal sealed record PhoneSecret(string Secret, string Picture, string Packed);

internal sealed record SetupForm(string? SetupCode, string? Name, string? Password, string? Packed, string? PhoneCode);

internal sealed record SignInForm(string? Name, string? Password);

internal sealed record CodeForm(string? Code);

/// <summary>What went wrong, in words for the host.</summary>
internal sealed record Trouble(string Problem, bool IsTooOld = false);

/// <summary>The way in. All of these answer to anybody, so each looks for itself how far somebody has come.</summary>
internal static class AccountApi
{
    public static void MapAccounts(this WebApplication app)
    {
        var open = app.MapGroup("/api").AllowAnonymous();
        open.MapGet("/me", MeAsync);
        open.MapGet("/setup", NewSecretAsync);
        open.MapPost("/setup", SetUpAsync);
        open.MapPost("/signin", SignInAsync);
        open.MapPost("/signin/code", GiveCodeAsync);
        open.MapPost("/signout", async (SignInManager<PanelUser> signIn) => await signIn.SignOutAsync());
    }

    private static async Task<Me> MeAsync(HttpContext context, SignInManager<PanelUser> signIn, FirstAccount first, CancellationToken cancellation)
    {
        if (PanelApp.IsIn(context.User))
        {
            return new Me("in", context.User.Identity!.Name);
        }
        if (await first.IsMissingAsync(cancellation))
        {
            return new Me("setup");
        }
        return new Me(await signIn.GetTwoFactorAuthenticationUserAsync() is null ? "signin" : "code");
    }

    private static async Task<IResult> NewSecretAsync(FirstAccount first, SetupCode setup, PhoneCode phone, CancellationToken cancellation)
    {
        if (!await first.IsMissingAsync(cancellation))
        {
            return Results.Unauthorized();
        }
        setup.Show();
        var secret = PhoneCode.New();
        return Results.Ok(new PhoneSecret(PhoneCode.InGroups(secret), PhoneCode.PictureOf(secret), phone.Pack(secret)));
    }

    private static async Task<IResult> SetUpAsync(SetupForm form, FirstAccount first, CancellationToken cancellation) =>
        await first.MakeAsync(form.SetupCode, form.Name, form.Password, form.Packed, form.PhoneCode, cancellation) switch
        {
            null => Results.Unauthorized(),
            { EmergencyCodes: { } codes } => Results.Ok(codes),
            var result => Results.BadRequest(new Trouble(result.Problem!, result.IsTooOld)),
        };

    /// <summary>The first step. It leads to nothing but the second.</summary>
    private static async Task<IResult> SignInAsync(SignInForm form, SignInManager<PanelUser> signIn)
    {
        var user = await signIn.UserManager.FindByNameAsync(form.Name ?? "");
        if (user is null)
        {
            // Takes as long as a wrong password, so nobody learns which names there are
            signIn.UserManager.PasswordHasher.HashPassword(new PanelUser(), form.Password ?? "");
        }
        else if ((await signIn.PasswordSignInAsync(user, form.Password ?? "", isPersistent: false, lockoutOnFailure: true)).RequiresTwoFactor)
        {
            return Results.NoContent();
        }
        return Results.BadRequest(new Trouble("That is not right. After five wrong tries, an account is closed for five minutes."));
    }

    /// <summary>The second step. Only for whoever has just given the right password.</summary>
    private static async Task<IResult> GiveCodeAsync(CodeForm form, SignInManager<PanelUser> signIn, DiaryKeeper diary)
    {
        if (await signIn.GetTwoFactorAuthenticationUserAsync() is not { } user)
        {
            return Results.Unauthorized();
        }
        var typed = string.Concat((form.Code ?? "").Where(char.IsAsciiLetterOrDigit));
        var isFromPhone = typed.Length == 6 && typed.All(char.IsAsciiDigit);
        var done = isFromPhone
            ? await signIn.TwoFactorAuthenticatorSignInAsync(typed, isPersistent: false, rememberClient: false)
            : await signIn.TwoFactorRecoveryCodeSignInAsync(Emergency(typed));
        if (!done.Succeeded)
        {
            return Results.BadRequest(new Trouble("That code is not right, or it is too old. After five wrong ones, the account is closed for five minutes."));
        }
        await diary.WriteAsync(user.UserName!, isFromPhone ? "signed in" : "signed in with an emergency code");
        return Results.NoContent();
    }

    /// <summary>They are stored with a line in the middle.</summary>
    private static string Emergency(string typed) => typed.Length == 10 ? $"{typed[..5]}-{typed[5..]}".ToUpperInvariant() : typed;
}
