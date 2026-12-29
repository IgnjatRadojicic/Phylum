using System.Globalization;
using Microsoft.EntityFrameworkCore;
using Phylum.Launcher.Domain.Friends;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Server.Accounts;

/// <summary>The admin's side: the whitelist and the bans. Whoever has to go is sent home by the caller, who has the door.</summary>
internal sealed class AccountAdmin(AccountStore store, TimeProvider clock)
{
    /// <summary>More than anybody reads on a screen.</summary>
    private const int MostShown = 500;

    internal const char NumberSign = '@';

    private DateTime Now => clock.GetUtcNow().UtcDateTime;

    /// <summary>Those who want to join, the last one first.</summary>
    public async Task<IReadOnlyList<Waiting>> WaitingAsync(CancellationToken cancellation)
    {
        await using var db = store.Open();
        return await db.Requests.OrderByDescending(one => one.AskedAt).ThenByDescending(one => one.Id).Take(MostShown)
            .Select(one => new Waiting(one.Id, one.Name, one.AskedAt, one.Key.Substring(0, 4), db.Accounts.Any(account => account.Key == one.Key))).ToListAsync(cancellation);
    }

    /// <summary>For whoever has only the console. The panel asks the <see cref="PlayerBook"/>.</summary>
    public async Task<IReadOnlyList<Player>> PlayersAsync(CancellationToken cancellation)
    {
        await using var db = store.Open();
        var now = Now;
        return await db.Accounts.OrderBy(one => one.NameKey).Take(MostShown)
            .Select(one => new Player(one.Name, one.IsAllowed, one.LastSeenAt, one.MutedUntil > now ? one.MutedUntil : null,
                // The longest, if there are several. In a database nothing can come first or last
                one.Bans.Where(ban => ban.LiftedAt == null && (ban.Until == null || ban.Until > now)).OrderBy(ban => ban.Until == null ? 0 : 1).ThenByDescending(ban => ban.Until)
                    .Select(ban => new Banned(ban.Until, ban.Reason)).FirstOrDefault())).ToListAsync(cancellation);
    }

    /// <summary>Puts somebody on the whitelist who has asked, or who is known here.</summary>
    /// <param name="who">Their name, or their number in the list of those who wait, such as "@3": two of them can have the same name. No name has an @.</param>
    public async Task<Allowed> AllowAsync(string who, Giver by, CancellationToken cancellation)
    {
        using var change = await store.ChangeAsync(cancellation);
        await using var db = store.Open();
        var number = who.StartsWith(NumberSign) && int.TryParse(who.AsSpan(1), NumberStyles.None, CultureInfo.InvariantCulture, out var value) ? value : -1;
        var upper = who.ToUpperInvariant();
        var asked = await db.Requests.Where(one => one.Id == number || one.NameKey == upper).Take(3).ToListAsync(cancellation);
        if (asked.Find(one => one.Id == number) is { } exactly)
        {
            asked = [exactly];
        }
        var known = await db.Accounts.SingleOrDefaultAsync(one => one.NameKey == upper, cancellation);
        // Whoever has the name here is not always the one who asked under it
        if (asked.Count > 1 || asked is [{ } other] && other.Id != number && known is not null && known.Key != other.Key)
        {
            return new Allowed(AllowResult.SeveralHaveThisName, who);
        }
        if (asked is not [var request])
        {
            if (known is null)
            {
                return new Allowed(AllowResult.Unknown, who);
            }
            known.IsAllowed = true;
            known.History.Add(EntryOf(HistoryKind.Allowed, by));
            await db.SaveChangesAsync(cancellation);
            return new Allowed(AllowResult.Done, known.Name);
        }
        var account = await db.Accounts.SingleOrDefaultAsync(one => one.Key == request.Key, cancellation);
        if (account is null)
        {
            if (!ProfileName.TryCreate(request.Name, out var wanted))
            {
                throw new InvalidDataException($"Request {request.Id} is damaged.");
            }
            db.Accounts.Add(account = AccountKey.NewAccount(await FreeNameAsync(db, wanted, cancellation), request.Key, Now));
        }
        account.IsAllowed = true;
        account.History.Add(EntryOf(HistoryKind.Allowed, by));
        db.Requests.Remove(request);
        await db.SaveChangesAsync(cancellation);
        return new Allowed(AllowResult.Done, account.Name);
    }

    /// <summary>Takes somebody off the whitelist. Their account and what they have won stay.</summary>
    /// <returns>Null if nobody has this name here.</returns>
    public Task<KeyFingerprint?> TakeOffAsync(string name, Giver by, CancellationToken cancellation) => ChangeAsync(name, (_, account) =>
    {
        account.IsAllowed = false;
        account.History.Add(EntryOf(HistoryKind.TakenOff, by));
    }, cancellation);

    /// <summary>They are about to be sent home. The list and their progress stay as they are.</summary>
    /// <param name="length">For so long they cannot come back. None: they can at once. A longer one from before stays: only <see cref="UnbanAsync"/> ends that.</param>
    /// <returns>Null if nobody has this name here. And when they can come back, or null for at once.</returns>
    public async Task<(KeyFingerprint? Key, DateTime? Until)> KickAsync(string name, TimeSpan length, string reason, Giver by, CancellationToken cancellation)
    {
        DateTime? until = null;
        var key = await ChangeAsync(name, (now, account) =>
        {
            until = new[] { account.AwayUntil ?? now, now + length }.Max() is var end && end > now ? end : null;
            account.AwayUntil = until;
            account.History.Add(EntryOf(HistoryKind.Kicked, by, reason, until));
        }, cancellation);
        return (key, until);
    }

    /// <inheritdoc cref="TakeOffAsync"/>
    public Task<KeyFingerprint?> NoteAsync(string name, HistoryKind kind, string? text, Giver by, CancellationToken cancellation) =>
        ChangeAsync(name, (_, account) => account.History.Add(EntryOf(kind, by, text)), cancellation);

    /// <param name="length">Null: for ever.</param>
    /// <inheritdoc cref="TakeOffAsync"/>
    public Task<KeyFingerprint?> BanAsync(string name, TimeSpan? length, string reason, Giver by, CancellationToken cancellation) => ChangeAsync(name, (now, account) =>
    {
        account.Bans.Add(new Ban { From = now, Until = now + length, Reason = Cut(reason, Ban.LongestReason) });
        account.History.Add(EntryOf(HistoryKind.Banned, by, reason, now + length));
    }, cancellation);

    /// <summary>Whether somebody is banned for longer than this, counted from when it was given.</summary>
    public async Task<bool> IsBannedForLongerAsync(string name, TimeSpan length, CancellationToken cancellation)
    {
        await using var db = store.Open();
        var upper = name.ToUpperInvariant();
        return (await db.Bans.InForce(Now).Where(ban => ban.Account.NameKey == upper).Select(ban => new { ban.From, ban.Until }).ToListAsync(cancellation)).Any(ban => ban.Until is null || ban.Until - ban.From > length);
    }

    /// <summary>Takes all bans back, and lets them come back at once if they were sent home for a while.</summary>
    /// <inheritdoc cref="TakeOffAsync"/>
    public Task<KeyFingerprint?> UnbanAsync(string name, Giver by, CancellationToken cancellation) => ChangeAsync(name, (now, account) =>
    {
        account.AwayUntil = null;
        account.History.Add(EntryOf(HistoryKind.Unbanned, by));
        foreach (var ban in account.Bans.Where(ban => ban.LiftedAt is null))
        {
            ban.LiftedAt = now;
        }
    }, cancellation);

    /// <param name="length">Null: they may write again.</param>
    /// <inheritdoc cref="TakeOffAsync"/>
    public Task<KeyFingerprint?> MuteAsync(string name, TimeSpan? length, string reason, Giver by, CancellationToken cancellation) => ChangeAsync(name, (now, account) =>
    {
        account.MutedUntil = now + length;
        account.History.Add(EntryOf(length is null ? HistoryKind.Unmuted : HistoryKind.Muted, by, reason, account.MutedUntil));
    }, cancellation);

    /// <summary>For a player who has their key but lost the recovery code: they get a new one at their next visit.</summary>
    /// <inheritdoc cref="TakeOffAsync"/>
    public Task<KeyFingerprint?> RenewRecoveryCodeAsync(string name, Giver by, CancellationToken cancellation) => ChangeAsync(name, (_, account) =>
    {
        (account.RecoveryHash, account.SentRecoveryHash) = (null, null);
        account.History.Add(EntryOf(HistoryKind.NewCode, by));
    }, cancellation);

    /// <summary>Under which name their progress is stored.</summary>
    public async Task<SaveKey?> SaveOfAsync(string name, CancellationToken cancellation)
    {
        await using var db = store.Open();
        var upper = name.ToUpperInvariant();
        return SaveKey.TryCreate(await db.Accounts.Where(one => one.NameKey == upper).Select(one => one.Save).SingleOrDefaultAsync(cancellation), out var save) ? save : null;
    }

    public async Task<bool> IsKnownAsync(string name, CancellationToken cancellation)
    {
        await using var db = store.Open();
        var upper = name.ToUpperInvariant();
        return await db.Accounts.AnyAsync(one => one.NameKey == upper, cancellation);
    }

    private HistoryEntry EntryOf(HistoryKind kind, Giver by, string? text = null, DateTime? until = null) =>
        new() { At = Now, Kind = kind, By = Cut(by.Name, HistoryEntry.LongestName), Text = string.IsNullOrWhiteSpace(text) ? null : Cut(text, HistoryEntry.LongestText), Until = until };

    private static string Cut(string text, int most) => text.Length <= most ? text : text[..most];

    private async Task<KeyFingerprint?> ChangeAsync(string name, Action<DateTime, Account> what, CancellationToken cancellation)
    {
        using var change = await store.ChangeAsync(cancellation);
        await using var db = store.Open();
        var upper = name.ToUpperInvariant();
        if (await db.Accounts.Include(one => one.Bans).SingleOrDefaultAsync(one => one.NameKey == upper, cancellation) is not { } account)
        {
            return null;
        }
        what(Now, account);
        await db.SaveChangesAsync(cancellation);
        return AccountKey.Read(account.Key);
    }

    /// <summary>The admin has said yes to this player, so a name that is gone meanwhile gets a number behind it.</summary>
    private static async Task<ProfileName> FreeNameAsync(AccountsDb db, ProfileName wanted, CancellationToken cancellation)
    {
        for (var (name, number) = (wanted, 2); ; name = wanted.WithNumber(number++))
        {
            var key = Account.KeyOf(name);
            if (!await db.Accounts.AnyAsync(one => one.NameKey == key, cancellation))
            {
                return name;
            }
        }
    }
}

/// <param name="KeyStart">Tells two of the same name apart.</param>
/// <param name="IsKnown">Whether they have an account here, and are only not on the list.</param>
internal sealed record Waiting(int Number, string Name, DateTime AskedAt, string KeyStart, bool IsKnown);

/// <param name="Ban">Null: they are not banned.</param>
internal sealed record Player(string Name, bool IsAllowed, DateTime LastSeenAt, DateTime? MutedUntil, Banned? Ban);

/// <param name="Until">Null: for ever.</param>
internal sealed record Banned(DateTime? Until, string Reason);

internal enum AllowResult
{
    Done,
    Unknown,
    SeveralHaveThisName,
}

/// <param name="Name">What they are called here.</param>
internal sealed record Allowed(AllowResult Result, string Name);
