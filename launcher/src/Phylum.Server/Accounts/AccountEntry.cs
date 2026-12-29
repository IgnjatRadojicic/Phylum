using Microsoft.EntityFrameworkCore;
using Phylum.Launcher.Application.Friends;
using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Launcher.Domain.Servers;

namespace Phylum.Server.Accounts;

/// <summary>The players' side: who may come in here, and as whom.</summary>
internal sealed class AccountEntry(AccountStore store, ServerOptions options, NewcomerLimit newcomers, TimeProvider clock) : IEntry
{
    /// <summary>Enough for an admin to look through. The oldest make room.</summary>
    internal const int MostRequests = 200;

    private DateTime Now => clock.GetUtcNow().UtcDateTime;

    public async Task<bool> IsWelcomeAsync(KeyFingerprint key, CancellationToken cancellation)
    {
        await using var db = store.Open();
        var text = AccountKey.Of(key);
        var (needsList, now) = (options.Entry == EntryKind.Whitelist, Now);
        return await db.Accounts.Where(one => one.Key == text && (one.IsAllowed || !needsList) && (one.AwayUntil == null || one.AwayUntil <= now)).AnyAsync(cancellation)
            && await db.Bans.InForce(Now).Where(ban => ban.Account.Key == text).FirstOrDefaultAsync(cancellation) is null;
    }

    public async Task<Admission> AskAsync(Caller caller, CancellationToken cancellation)
    {
        using var change = await store.ChangeAsync(cancellation);
        await using var db = store.Open();
        var key = AccountKey.Of(caller.Who.Key);
        var isRedeeming = false;
        var account = await db.Accounts.SingleOrDefaultAsync(one => one.Key == key, cancellation);
        if (caller.RecoveryHash is { } hash)
        {
            if (account is null)
            {
                account = await db.Accounts.SingleOrDefaultAsync(one => one.RecoveryHash == hash || one.SentRecoveryHash == hash, cancellation);
                if (account is null)
                {
                    return new Admission.Refused(Refusal.WrongRecoveryCode);
                }
                isRedeeming = true;
            }
            else if (account.UsedRecoveryHash != hash)  // Else they have it back already, and only the answer was lost
            {
                return new Admission.Refused(Refusal.HasAccount);
            }
        }
        if (account is not null && await db.Bans.InForce(Now).Where(ban => ban.AccountId == account.Id).OrderByDescending(ban => ban.Until == null).ThenByDescending(ban => ban.Until)
                .FirstOrDefaultAsync(cancellation) is { } ban)
        {
            return new Admission.Refused(Refusal.Banned, ban.Reason, ban.Until is { } until ? new DateTimeOffset(until) : null);
        }
        if (account?.AwayUntil is { } away && away > Now)
        {
            var why = await db.History.Where(one => one.AccountId == account.Id && one.Kind == HistoryKind.Kicked).OrderByDescending(one => one.At).ThenByDescending(one => one.Id).Select(one => one.Text).FirstOrDefaultAsync(cancellation);
            return new Admission.Refused(Refusal.SentAway, why, new DateTimeOffset(away));
        }
        if (isRedeeming)
        {
            // The code has done its work. They need a new one: this one may have been seen
            (account!.Key, account.UsedRecoveryHash, account.RecoveryHash, account.SentRecoveryHash) = (key, caller.RecoveryHash, null, null);
        }

        var invite = await FindInviteAsync(db, caller, cancellation);
        if (options.Entry == EntryKind.Whitelist && account is not { IsAllowed: true } && invite is null)
        {
            var isNoted = await RememberAsync(db, caller, account, key, cancellation);
            await db.SaveChangesAsync(cancellation);  // With the new key of whoever got their account back
            return new Admission.Refused(caller.Secret.Length > 0 ? Refusal.OldCode : isNoted ? Refusal.NotOnList : Refusal.TooManyNew);
        }
        if (account is null)
        {
            var name = Account.KeyOf(caller.Who.Name);
            if (await db.Accounts.AnyAsync(one => one.NameKey == name, cancellation))
            {
                return new Admission.Refused(Refusal.NameTaken);  // The code is not used up by that
            }
            if (invite is null && newcomers.TakeAccount(caller.From) is not Newcomer.Fine and var tooMany)
            {
                return new Admission.Refused(tooMany == Newcomer.TooManyInAll ? Refusal.TooManyNewHere : Refusal.TooManyNew);
            }
            account = AccountKey.NewAccount(caller.Who.Name, key, Now);
            db.Accounts.Add(account);
        }
        account.LastSeenAt = Now;
        if (invite is not null)
        {
            // Used up even if they were on the list: kept, it would bring them back after the admin has taken them off
            (account.IsAllowed, invite.UsedBy, invite.UsedAt) = (true, account, Now);
        }
        db.Requests.RemoveRange(await db.Requests.Where(one => one.Key == key).ToListAsync(cancellation));
        await db.SaveChangesAsync(cancellation);
        return SaveKey.TryCreate(account.Save, out var save) && ProfileName.TryCreate(account.Name, out var here)
            ? new Admission.Welcome(save, here, StaysHere: true, NeedsRecoveryCode: account.RecoveryHash is null, MutedUntil: account.MutedUntil is { } muted ? new DateTimeOffset(muted) : null)
            : throw new InvalidDataException($"Account {account.Id} is damaged.");
    }

    public bool HasAccounts => true;

    /// <summary>Each code is for one player, and ends only by being used or too old.</summary>
    public bool HasCode => true;

    public event Action? CodeEnded
    {
        add { }
        remove { }
    }

    public TimeSpan CodeLasts { get; } = TimeSpan.FromHours(24);

    public async Task ExpectAsync(Invitation invitation, CancellationToken cancellation)
    {
        await using var db = store.Open();
        db.Invites.Add(new Invite { SecretHash = Invitation.HashOf(invitation.Secret), CreatedAt = Now, ExpiresAt = invitation.Expires.UtcDateTime });
        await db.SaveChangesAsync(cancellation);
    }

    /// <summary>Sent home is not banned: <see cref="AccountAdmin"/> decides whether they may come back.</summary>
    public void Forget(KeyFingerprint key)
    {
    }

    public async Task<RecoveryCode?> NewRecoveryCodeAsync(KeyFingerprint key, CancellationToken cancellation)
    {
        var text = AccountKey.Of(key);
        var code = RecoveryCode.New();
        using var change = await store.ChangeAsync(cancellation);
        await using var db = store.Open();
        if (await db.Accounts.SingleOrDefaultAsync(one => one.Key == text, cancellation) is not { } account)
        {
            return null;
        }
        if (account.RecoveryHash is not null)
        {
            return null;
        }
        account.SentRecoveryHash = code.Hash;
        await db.SaveChangesAsync(cancellation);
        return code;
    }

    public async Task ConfirmRecoveryCodeAsync(KeyFingerprint key, CancellationToken cancellation)
    {
        var text = AccountKey.Of(key);
        using var change = await store.ChangeAsync(cancellation);
        await using var db = store.Open();
        if (await db.Accounts.SingleOrDefaultAsync(one => one.Key == text, cancellation) is { SentRecoveryHash: { } sent } account)
        {
            (account.RecoveryHash, account.SentRecoveryHash) = (sent, null);
            await db.SaveChangesAsync(cancellation);
        }
    }

    private async Task<Invite?> FindInviteAsync(AccountsDb db, Caller caller, CancellationToken cancellation)
    {
        if (caller.Secret.Length == 0)
        {
            return null;
        }
        var (hash, now) = (Invitation.HashOf(caller.Secret.Span), Now);
        return await db.Invites.SingleOrDefaultAsync(one => one.SecretHash == hash && one.UsedAt == null && one.ExpiresAt > now, cancellation);
    }

    /// <summary>For the admin's list of those who want to join.</summary>
    /// <returns>False if there is no more room for one from their home.</returns>
    private async Task<bool> RememberAsync(AccountsDb db, Caller caller, Account? account, string key, CancellationToken cancellation)
    {
        // Whoever is known here asks under the name they have here. Else somebody who was sent away could ask as somebody else
        var (name, nameKey) = account is null ? (caller.Who.Name.Value, Account.KeyOf(caller.Who.Name)) : (account.Name, account.NameKey);
        if (await db.Requests.SingleOrDefaultAsync(one => one.Key == key, cancellation) is { } earlier)
        {
            (earlier.Name, earlier.NameKey, earlier.AskedAt) = (name, nameKey, Now);
            return true;
        }
        if (newcomers.TakeRequest(caller.From) != Newcomer.Fine)
        {
            return false;  // Else one alone could fill the list
        }
        db.Requests.RemoveRange(await db.Requests.OrderByDescending(one => one.AskedAt).ThenByDescending(one => one.Id).Skip(MostRequests - 1).ToListAsync(cancellation));
        db.Requests.Add(new Request { Key = key, Name = name, NameKey = nameKey, AskedAt = Now });
        return true;
    }
}

internal static class AccountKey
{
    public static string Of(KeyFingerprint key) => Convert.ToHexStringLower(key.Value);

    public static KeyFingerprint? Read(string text) => KeyFingerprint.TryRead(Convert.FromHexString(text), out var key) ? key : null;

    public static Account NewAccount(ProfileName name, string key, DateTime now) => new()
    {
        Name = name.Value,
        NameKey = Account.KeyOf(name),
        Key = key,
        Save = SaveKey.NewAccount().Value,
        CreatedAt = now,
        LastSeenAt = now,
    };

    public static IQueryable<Ban> InForce(this IQueryable<Ban> bans, DateTime now) => bans.Where(ban => ban.LiftedAt == null && (ban.Until == null || ban.Until > now));
}
