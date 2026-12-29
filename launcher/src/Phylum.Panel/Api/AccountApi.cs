using System.Security.Claims;
using Microsoft.AspNetCore.Identity;
using Phylum.Panel.Accounts;
using Phylum.Panel.Web;

namespace Phylum.Panel.Api;

/// <param name="Stage">What the page has to show: "setup", "signin", "code" or "in".</param>
/// <param name="Role">Only once somebody is in. It decides what the page shows. What they may do is checked with each request.</param>
internal sealed record Me(string Stage, string? Name = null, string? Role = null);

/// <param name="Packed">The secret, sealed. It comes back with the first code, and until then nothing is stored.</param>
internal sealed record PhoneSecret(string Secret, string Picture, string Packed);

internal sealed record SetupForm(string? SetupCode, NewAccountForm? Account);

/// <param name="Code">From the link.</param>
internal sealed record JoinForm(string? Code, NewAccountForm? Account);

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
        open.MapPost("/join/phone", InvitedSecretAsync);
        open.MapPost("/join", JoinAsync);
        open.MapPost("/signin", SignInAsync);
        open.MapPost("/signin/code", GiveCodeAsync);
        open.MapPost("/signout", SignOutAsync);
    }

    private static async Task<Me> MeAsync(HttpContext context, SignInManager<PanelUser> signIn, NewAccounts accounts, CancellationToken cancellation)
    {
        if (PanelApp.IsIn(context.User))
        {
            return new Me("in", context.User.Identity!.Name, context.User.FindFirstValue(ClaimTypes.Role));
        }
        if (!context.IsFromWeb() && await accounts.IsAdminMissingAsync(cancellation))
        {
            return new Me("setup");
        }
        return new Me(await signIn.GetTwoFactorAuthenticationUserAsync() is null ? "signin" : "code");
    }

    private static async Task<IResult> NewSecretAsync(HttpContext context, NewAccounts accounts, SetupCode setup, PhoneCode phone, CancellationToken cancellation)
    {
        // The first account is made on the server's own computer, or through SSH. Out there everybody could try
        if (context.IsFromWeb() || !await accounts.IsAdminMissingAsync(cancellation))
        {
            return Results.Unauthorized();
        }
        setup.Show();
        return Results.Ok(NewSecret(phone));
    }

    private static async Task<IResult> SetUpAsync(SetupForm form, HttpContext context, NewAccounts accounts, CancellationToken cancellation) =>
        context.IsFromWeb() ? Results.Unauthorized() : Tell(await accounts.MakeFirstAsync(form.SetupCode, form.Account ?? new(null, null, null, null), cancellation), Results.Unauthorized());

    private static async Task<IResult> InvitedSecretAsync(CodeForm form, HttpContext context, GuessLimit limit, Invitations invitations, PhoneCode phone, CancellationToken cancellation) =>
        await invitations.FindAsync(form.Code, cancellation) is null ? NoInvitation(context, limit) : Results.Ok(NewSecret(phone));

    private static async Task<IResult> JoinAsync(JoinForm form, HttpContext context, GuessLimit limit, NewAccounts accounts, CancellationToken cancellation) =>
        await accounts.AcceptAsync(form.Code, form.Account ?? new(null, null, null, null), cancellation) is { } result ? Tell(result, UsedUp) : NoInvitation(context, limit);

    /// <summary>Only whoever has no good link is counted. Else a crowd could keep out those who have one.</summary>
    private static IResult NoInvitation(HttpContext context, GuessLimit limit) => context.IsFromWeb() && !limit.MayTry(context.Connection.RemoteIpAddress, null) ? TooOften : UsedUp;

    private static IResult TooOften => Results.Json(new Trouble("Too many tries. Wait a quarter of an hour."), statusCode: StatusCodes.Status429TooManyRequests);

    private static IResult UsedUp => Results.Json(new Trouble("This link was used already, or it is older than a day. Ask for a new one."), statusCode: StatusCodes.Status410Gone);

    private static PhoneSecret NewSecret(PhoneCode phone)
    {
        var secret = PhoneCode.New();
        return new PhoneSecret(PhoneCode.InGroups(secret), PhoneCode.PictureOf(secret), phone.Pack(secret));
    }

    private static IResult Tell(NewAccountResult? result, IResult none) => result switch
    {
        null => none,
        { EmergencyCodes: { } codes } => Results.Ok(codes),
        _ => Results.BadRequest(new Trouble(result.Problem!, result.IsTooOld)),
    };

    /// <summary>The first step. It leads to nothing but the second.</summary>
    private static async Task<IResult> SignInAsync(SignInForm form, HttpContext context, GuessLimit limit, KnownBrowser browsers, SignInManager<PanelUser> signIn, CancellationToken cancellation)
    {
        var isFromWeb = context.IsFromWeb();
        var known = isFromWeb ? browsers.Find(context, form.Name ?? "") : null;
        if (isFromWeb && !limit.MayTry(context.Connection.RemoteIpAddress, form.Name ?? "", known))
        {
            return TooOften;
        }
        var user = await signIn.UserManager.FindByNameAsync(form.Name ?? "");
        if (user is null)
        {
            // Takes as long as a wrong password, so nobody learns which names there are
            signIn.UserManager.PasswordHasher.HashPassword(new PanelUser(), form.Password ?? "");
        }
        else if ((await signIn.PasswordSignInAsync(user, form.Password ?? "", isPersistent: false, lockoutOnFailure: false)).RequiresTwoFactor)
        {
            if (isFromWeb)
            {
                limit.WasRight(context.Connection.RemoteIpAddress, form.Name ?? "", known);
            }
            return Results.NoContent();
        }
        if (!isFromWeb)
        {
            await Task.Delay(limit.WaitAfterWrong(form.Name ?? ""), cancellation);
        }
        return Results.BadRequest(new Trouble(isFromWeb ? "That is not right. After a few wrong tries you have to wait." : "That is not right."));
    }

    /// <summary>The second step. Only for whoever has just given the right password.</summary>
    private static async Task<IResult> GiveCodeAsync(CodeForm form, HttpContext context, KnownBrowser browsers, SignInManager<PanelUser> signIn, TimeProvider clock, DiaryKeeper diary)
    {
        if (await signIn.GetTwoFactorAuthenticationUserAsync() is not { } user)
        {
            return Results.Unauthorized();
        }
        var typed = string.Concat((form.Code ?? "").Where(char.IsAsciiLetterOrDigit));
        var isFromPhone = typed.Length == 6 && typed.All(char.IsAsciiDigit);
        if (isFromPhone && PhoneCode.StepOf(await signIn.UserManager.GetAuthenticatorKeyAsync(user) ?? "", typed) is { } step)
        {
            if (step <= user.LastPhoneStep)
            {
                return Results.BadRequest(new Trouble("That code was used already. Wait for the next one: they change every 30 seconds."));
            }
            user.LastPhoneStep = step;
            if (!(await signIn.UserManager.UpdateAsync(user)).Succeeded)
            {
                return Results.BadRequest(new Trouble("That did not work. Try the next code."));  // Somebody was as quick with the same one
            }
        }
        var done = isFromPhone
            ? await signIn.TwoFactorAuthenticatorSignInAsync(typed, isPersistent: false, rememberClient: false)
            : await signIn.TwoFactorRecoveryCodeSignInAsync(Emergency(typed));
        if (!done.Succeeded)
        {
            if (!isFromPhone && !done.IsLockedOut)
            {
                await signIn.UserManager.AccessFailedAsync(user);  // Identity counts only those from the phone
            }
            return Results.BadRequest(new Trouble("That code is not right, or it is too old. After five wrong ones, the account is closed for five minutes."));
        }
        if (context.IsFromWeb())
        {
            browsers.Remember(context, user.UserName!);
        }
        user.LastSignInAt = clock.GetUtcNow().UtcDateTime;
        await signIn.UserManager.UpdateAsync(user);
        await diary.WriteAsync(user.UserName!, isFromPhone ? "signed in" : "signed in with an emergency code");
        return Results.NoContent();
    }

    /// <summary>It counts for all browsers that somebody is signed in with, and for whoever may have copied the cookie.</summary>
    private static async Task SignOutAsync(HttpContext context, SignInManager<PanelUser> signIn)
    {
        if (await signIn.UserManager.GetUserAsync(context.User) is { } user)
        {
            await signIn.UserManager.UpdateSecurityStampAsync(user);
        }
        await signIn.SignOutAsync();
    }

    /// <summary>They are stored with a line in the middle.</summary>
    private static string Emergency(string typed) => typed.Length == 10 ? $"{typed[..5]}-{typed[5..]}".ToUpperInvariant() : typed;
}
