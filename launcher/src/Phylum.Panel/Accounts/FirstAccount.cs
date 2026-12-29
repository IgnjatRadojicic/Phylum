using Microsoft.AspNetCore.Identity;
using Microsoft.EntityFrameworkCore;

namespace Phylum.Panel.Accounts;

/// <param name="IsTooOld">The secret for the phone is worth nothing any more, so a new one is needed.</param>
internal sealed record FirstAccountResult(IReadOnlyList<string>? EmergencyCodes, string? Problem = null, bool IsTooOld = false);

/// <summary>Makes the very first account. All in one step: there is never one with a password alone.</summary>
internal sealed class FirstAccount(UserManager<PanelUser> users, IUserStore<PanelUser> store, PanelDb db, SetupCode setup, PhoneCode phone, DiaryKeeper diary)
{
    private const int MostEmergencyCodes = 10;

    private static readonly SemaphoreSlim OneAtATime = new(1);

    public async Task<bool> IsMissingAsync(CancellationToken cancellation) => !await db.Users.AnyAsync(cancellation);

    /// <returns>Null if there is an account already.</returns>
    public async Task<FirstAccountResult?> MakeAsync(string? setupCode, string? name, string? password, string? packed, string? phoneCode, CancellationToken cancellation)
    {
        await OneAtATime.WaitAsync(cancellation);
        try
        {
            if (!await IsMissingAsync(cancellation))
            {
                return null;
            }
            if (phone.Unpack(packed) is not { } secret)
            {
                return new(null, "This page was open for too long. Remove Phylum from the app, and look at the new picture with it.", IsTooOld: true);
            }
            if (!setup.IsRight(setupCode))
            {
                return new(null, "That is not the code from the log. After five wrong tries there is a new one in it.");
            }
            return await MakeAsync(name?.Trim() ?? "", password ?? "", secret, phoneCode ?? "");
        }
        finally
        {
            OneAtATime.Release();
        }
    }

    private async Task<FirstAccountResult> MakeAsync(string name, string password, string secret, string phoneCode)
    {
        await using var all = await db.Database.BeginTransactionAsync();  // Without the phone's code, none of it counts
        var user = new PanelUser { UserName = name };
        var made = await users.CreateAsync(user, password);
        if (!made.Succeeded)
        {
            return new(null, string.Join(' ', made.Errors.Select(error => error.Description)));
        }
        await ((IUserAuthenticatorKeyStore<PanelUser>)store).SetAuthenticatorKeyAsync(user, secret, CancellationToken.None);
        await users.UpdateAsync(user);
        if (!await users.VerifyTwoFactorTokenAsync(user, users.Options.Tokens.AuthenticatorTokenProvider, string.Concat(phoneCode.Where(char.IsAsciiDigit))))
        {
            return new(null, "The six digits are not right. They change every 30 seconds. If it goes on, compare the clocks of your phone and this computer.");
        }
        await users.SetTwoFactorEnabledAsync(user, true);
        var codes = await users.GenerateNewTwoFactorRecoveryCodesAsync(user, MostEmergencyCodes);
        await diary.WriteAsync(name, "made the first account");
        await all.CommitAsync();
        setup.Use();
        return new([.. codes!]);
    }
}
