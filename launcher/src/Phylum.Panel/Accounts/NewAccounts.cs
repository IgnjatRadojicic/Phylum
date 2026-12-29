using Microsoft.AspNetCore.Identity;
using Microsoft.EntityFrameworkCore;

namespace Phylum.Panel.Accounts;

internal sealed record NewAccountForm(string? Name, string? Password, string? Packed, string? PhoneCode);

/// <param name="IsTooOld">The secret for the phone is worth nothing any more, so a new one is needed.</param>
internal sealed record NewAccountResult(IReadOnlyList<string>? EmergencyCodes, string? Problem = null, bool IsTooOld = false);

/// <summary>Makes accounts: the first one with the code from the log, all others with a link. All in one step: there is never one with a password alone.</summary>
internal sealed class NewAccounts(UserManager<PanelUser> users, IUserStore<PanelUser> store, PanelDb db, SetupCode setup, Invitations invitations, PhoneCode phone, DiaryKeeper diary)
{
    private const int MostEmergencyCodes = 10, LongestName = 32;

    private static readonly SemaphoreSlim OneAtATime = new(1);

    /// <summary>Moderators alone cannot look after a server, so then the first account can be made once more.</summary>
    public async Task<bool> IsAdminMissingAsync(CancellationToken cancellation) => !await db.Users.AnyAsync(user => user.Role == PanelRole.Admin, cancellation);

    /// <returns>Null if there is an admin already.</returns>
    public Task<NewAccountResult?> MakeFirstAsync(string? setupCode, NewAccountForm form, CancellationToken cancellation) => AloneAsync(async () =>
    {
        if (!await IsAdminMissingAsync(cancellation))
        {
            return null;
        }
        if (phone.Unpack(form.Packed) is not { } secret)
        {
            return TooOld;
        }
        if (!setup.IsRight(setupCode))
        {
            return new(null, "That is not the code from the log. After five wrong tries there is a new one in it.");
        }
        var result = await MakeAsync(PanelRole.Admin, form, secret, "made the first account", () => Task.FromResult(true));
        if (result?.EmergencyCodes is not null)
        {
            setup.Use();
        }
        return result;
    }, cancellation);

    /// <returns>Null if the link is good for nothing any more.</returns>
    public Task<NewAccountResult?> AcceptAsync(string? code, NewAccountForm form, CancellationToken cancellation) => AloneAsync(async () =>
    {
        if (await invitations.FindAsync(code, cancellation) is not { } invitation)
        {
            return null;
        }
        return phone.Unpack(form.Packed) is { } secret
            ? await MakeAsync(PanelRole.Moderator, form, secret, $"made an account as moderator, with a link from {invitation.MadeBy}", () => invitations.UseAsync(invitation))
            : TooOld;
    }, cancellation);

    private static NewAccountResult TooOld => new(null, "This page was open for too long. Remove Phylum from the app, and look at the new picture with it.", IsTooOld: true);

    private static async Task<NewAccountResult?> AloneAsync(Func<Task<NewAccountResult?>> make, CancellationToken cancellation)
    {
        await OneAtATime.WaitAsync(cancellation);
        try
        {
            return await make();
        }
        finally
        {
            OneAtATime.Release();
        }
    }

    /// <param name="use">Uses up what the account is made with. False: somebody else was quicker.</param>
    private async Task<NewAccountResult?> MakeAsync(PanelRole role, NewAccountForm form, string secret, string words, Func<Task<bool>> use)
    {
        if (form.Name?.Trim().Length > LongestName)
        {
            return new(null, $"The name has {LongestName} letters at most.");
        }
        await using var all = await db.Database.BeginTransactionAsync();  // Without the phone's code, none of it counts
        var user = new PanelUser { UserName = form.Name?.Trim() ?? "", Role = role };
        var made = await users.CreateAsync(user, form.Password ?? "");
        if (!made.Succeeded)
        {
            return new(null, string.Join(' ', made.Errors.Select(error => error.Description)));
        }
        await ((IUserAuthenticatorKeyStore<PanelUser>)store).SetAuthenticatorKeyAsync(user, secret, CancellationToken.None);
        await users.UpdateAsync(user);
        if (!await users.VerifyTwoFactorTokenAsync(user, users.Options.Tokens.AuthenticatorTokenProvider, string.Concat((form.PhoneCode ?? "").Where(char.IsAsciiDigit))))
        {
            return new(null, "The six digits are not right. They change every 30 seconds. If it goes on, compare the clocks of your phone and this computer.");
        }
        await users.SetTwoFactorEnabledAsync(user, true);
        var codes = await users.GenerateNewTwoFactorRecoveryCodesAsync(user, MostEmergencyCodes);
        if (!await use())
        {
            return null;
        }
        await diary.WriteAsync(user.UserName, words);
        await all.CommitAsync();
        return new([.. codes!]);
    }
}
