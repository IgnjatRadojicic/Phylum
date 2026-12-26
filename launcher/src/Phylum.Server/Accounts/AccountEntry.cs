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
        var needsList = options.Entry == EntryKind.Whitelist;
        return await db.Accounts.Where(one => one.Key == text && (one.IsAllowed || !needsList)).AnyAsync(cancellation)
            && await db.Bans.InForce(Now).Where(ban => ban.Account.Key == text).FirstOrDefaultAsync(cancellation) is null;
    }

    public async Task<Admission> AskAsync(Caller caller, CancellationToken cancellation)
    {
        using var change = await store.ChangeAsync(cancellation);
        await using var db = store.Open();
        var key = AccountKey.Of(caller.Who.Key);
        KeyFingerprint? replaced = null;
        var account = await db.Accounts.SingleOrDefaultAsync(one => one.Key == key, cancellation);
        if (caller.Recovery is { } recovery)
        {
            if (account is not null)
            {
                return new Admission.Refused(Refusal.HasAccount);
            }
            var hash = recovery.Hash;
            account = await db.Accounts.SingleOrDefaultAsync(one => one.RecoveryHash == hash, cancellation);
            if (account is null)
            {
                return new Admission.Refused(Refusal.WrongRecoveryCode);
            }
        }
        if (account is not null && await db.Bans.InForce(Now).Where(ban => ban.AccountId == account.Id).OrderByDescending(ban => ban.Until == null).ThenByDescending(ban => ban.Until)
                .FirstOrDefaultAsync(cancellation) is { } ban)
        {
            return new Admission.Refused(Refusal.Banned, ban.Reason, ban.Until is { } until ? new DateTimeOffset(until) : null);
        }
        if (caller.Recovery is not null)
        {
            // The code has done its work. They need a new one: this one may have been seen
            replaced = AccountKey.Read(account!.Key);
            (account.Key, account.RecoveryHash) = (key, null);
        }

        var invite = await FindInviteAsync(db, caller, cancellation);
        if (options.Entry == EntryKind.Whitelist && account is not { IsAllowed: true } && invite is null)
        {
            var refused = caller.Secret.Length > 0 ? Refusal.OldCode : Refusal.NotOnList;
            await RememberAsync(db, caller, key, cancellation);
            await db.SaveChangesAsync(cancellation);  // With the new key of whoever got their account back
            return new Admission.Refused(refused);
        }
        if (account is null)
        {
            var name = Account.KeyOf(caller.Who.Name);
            if (await db.Accounts.AnyAsync(one => one.NameKey == name, cancellation))
            {
                return new Admission.Refused(Refusal.NameTaken);  // The code is not used up by that
            }
            if (invite is null && !newcomers.TryTake(caller.From))
            {
                return new Admission.Refused(Refusal.TooManyNew);
            }
            account = AccountKey.NewAccount(caller.Who.Name, key, Now);
            db.Accounts.Add(account);
        }
        account.LastSeenAt = Now;
        if (invite is not null && !account.IsAllowed)
        {
            (account.IsAllowed, invite.UsedBy, invite.UsedAt) = (true, account, Now);
        }
        db.Requests.RemoveRange(await db.Requests.Where(one => one.Key == key).ToListAsync(cancellation));
        await db.SaveChangesAsync(cancellation);
        return SaveKey.TryCreate(account.Save, out var save) && ProfileName.TryCreate(account.Name, out var here)
            ? new Admission.Welcome(save, here, StaysHere: true, NeedsRecoveryCode: account.RecoveryHash is null, Replaces: replaced)
            : throw new InvalidDataException($"Account {account.Id} is damaged.");
    }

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
        account.RecoveryHash = code.Hash;
        await db.SaveChangesAsync(cancellation);
        return code;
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
    private async Task RememberAsync(AccountsDb db, Caller caller, string key, CancellationToken cancellation)
    {
        if (await db.Requests.SingleOrDefaultAsync(one => one.Key == key, cancellation) is { } earlier)
        {
            (earlier.Name, earlier.NameKey, earlier.AskedAt) = (caller.Who.Name.Value, Account.KeyOf(caller.Who.Name), Now);
            return;
        }
        if (!newcomers.TryTake(caller.From))
        {
            return;  // Else one alone could fill the list
        }
        db.Requests.RemoveRange(await db.Requests.OrderByDescending(one => one.AskedAt).ThenByDescending(one => one.Id).Skip(MostRequests - 1).ToListAsync(cancellation));
        db.Requests.Add(new Request { Key = key, Name = caller.Who.Name.Value, NameKey = Account.KeyOf(caller.Who.Name), AskedAt = Now });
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
