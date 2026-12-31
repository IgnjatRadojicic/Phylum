using System.Globalization;
using Microsoft.EntityFrameworkCore;
using Phylum.Fleets;
using Phylum.Launcher.Application.Playing;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Server.Accounts;

/// <summary>
/// What the host gives to players and takes from them. It is written down here first and only then sent to a fleet, again and again until the save that
/// comes back has its number in it. So nothing is lost or done twice, whatever crashes in between.
/// </summary>
internal sealed class ChangeBook(AccountStore store, TimeProvider clock) : IWaitingChanges
{
    /// <summary>For one player. They are done one after the other.</summary>
    internal const int MostWaiting = 50;

    private const int MostShown = 20;

    /// <param name="what">As it is called, such as "Blitz Alpha".</param>
    /// <returns>Its number in the list, or null if nobody has this name here, or too much waits for them already.</returns>
    public async Task<long?> AskAsync(string name, AccountChange change, string what, Giver by, CancellationToken cancellation)
    {
        using var one = await store.ChangeAsync(cancellation);
        await using var db = store.Open();
        var upper = name.ToUpperInvariant();
        var id = await db.Accounts.Where(account => account.NameKey == upper).Select(account => (int?)account.Id).SingleOrDefaultAsync(cancellation);
        if (id is null || await db.Changes.CountAsync(other => other.AccountId == id && other.State == ChangeState.Waiting, cancellation) >= MostWaiting)
        {
            return null;
        }
        var row = new PlayerChange
        {
            AccountId = id.Value, Number = change.Number, Kind = change.Kind, What = change.What, Level = change.Level, Rarity = change.Rarity, Text = Cut(change.Text, HistoryEntry.LongestText), Name = Cut(what, PlayerChange.LongestName),
            By = HistoryEntry.CutName(by.Name), AskedAt = clock.GetUtcNow().UtcDateTime,
        };
        db.Changes.Add(row);
        await db.SaveChangesAsync(cancellation);
        return row.Id;
    }

    public async Task<IReadOnlyList<AccountChange>> OfAsync(SaveKey save, CancellationToken cancellation)
    {
        await using var db = store.Open();
        return [.. (await db.Changes.AsNoTracking().Where(one => one.State == ChangeState.Waiting && one.Account.Save == save.Value).OrderBy(one => one.Id).ToListAsync(cancellation))
            .Select(one => new AccountChange(one.Number, one.Kind, (uint)one.What, one.Level, one.Rarity, one.Text))];
    }

    public async Task SettleAsync(SaveKey save, string number, ChangeAnswer answer, CancellationToken cancellation)
    {
        using var change = await store.ChangeAsync(cancellation);
        await using var db = store.Open();
        if (await db.Changes.SingleOrDefaultAsync(one => one.Number == number && one.Account.Save == save.Value, cancellation) is not { } row || row.State is ChangeState.Done or ChangeState.Refused)
        {
            return;
        }
        // Somebody may have withdrawn it at this very moment. If it is done all the same, that is what counts
        if (answer != ChangeAnswer.Done && row.State != ChangeState.Waiting)
        {
            return;
        }
        var now = clock.GetUtcNow().UtcDateTime;
        (row.State, row.Answer, row.SettledAt) = (answer == ChangeAnswer.Done ? ChangeState.Done : ChangeState.Refused, answer, now);
        if (answer == ChangeAnswer.Done)
        {
            db.History.Add(new HistoryEntry { AccountId = row.AccountId, At = now, Kind = KindOf(row.Kind), By = row.By, Text = row.Name });
        }
        await db.SaveChangesAsync(cancellation);
    }

    public async Task<bool> IsWaitingAsync(string number, CancellationToken cancellation)
    {
        await using var db = store.Open();
        return await db.Changes.AnyAsync(one => one.Number == number && one.State == ChangeState.Waiting, cancellation);
    }

    public async Task SettleAllAsync(SaveKey save, IReadOnlyList<string> numbers, CancellationToken cancellation)
    {
        List<string> open;
        await using (var db = store.Open())
        {
            // Nearly always none. A save keeps its last numbers, and comes back every few seconds
            open = await db.Changes.Where(one => one.Account.Save == save.Value && (one.State == ChangeState.Waiting || one.State == ChangeState.Withdrawn)).Select(one => one.Number).ToListAsync(cancellation);
        }
        foreach (var number in open.Where(numbers.Contains))
        {
            await SettleAsync(save, number, ChangeAnswer.Done, cancellation);
        }
    }

    /// <returns>What it was called, or null if it does not wait any more.</returns>
    public async Task<string?> WithdrawAsync(string name, long id, CancellationToken cancellation)
    {
        using var change = await store.ChangeAsync(cancellation);
        await using var db = store.Open();
        var upper = name.ToUpperInvariant();
        if (await db.Changes.SingleOrDefaultAsync(one => one.Id == id && one.Account.NameKey == upper && one.State == ChangeState.Waiting, cancellation) is not { } row)
        {
            return null;
        }
        (row.State, row.SettledAt) = (ChangeState.Withdrawn, clock.GetUtcNow().UtcDateTime);
        await db.SaveChangesAsync(cancellation);
        return row.Name;
    }

    /// <summary>How one stands.</summary>
    public async Task<(ChangeState State, ChangeAnswer? Answer)> LookAsync(long id, CancellationToken cancellation)
    {
        await using var db = store.Open();
        var row = await db.Changes.AsNoTracking().SingleAsync(one => one.Id == id, cancellation);
        return (row.State, row.Answer);
    }

    /// <summary>The last ones of a player, the newest first.</summary>
    public async Task<IReadOnlyList<ChangeView>> LastAsync(string name, CancellationToken cancellation)
    {
        await using var db = store.Open();
        var upper = name.ToUpperInvariant();
        return [.. (await db.Changes.AsNoTracking().Where(one => one.Account.NameKey == upper).OrderByDescending(one => one.State == ChangeState.Waiting).ThenByDescending(one => one.Id).Take(MostShown).ToListAsync(cancellation))
            .Select(one => new ChangeView(one.Id, one.Name, one.Kind.ToString(), one.By, one.AskedAt, one.State.ToString(), one.Answer is { } answer and not ChangeAnswer.Done ? Tell(answer) : null))];
    }

    /// <summary>The saves of all for whom something waits.</summary>
    public async Task<IReadOnlyList<SaveKey>> WaitingAsync(CancellationToken cancellation)
    {
        await using var db = store.Open();
        var saves = await db.Changes.Where(one => one.State == ChangeState.Waiting).Select(one => one.Account.Save).Distinct().ToListAsync(cancellation);
        return [.. saves.Select(text => SaveKey.TryCreate(text, out var save) ? save : null).OfType<SaveKey>()];
    }

    private static string Cut(string text, int most) => text.Length <= most ? text : text[..most];

    private static HistoryKind KindOf(ChangeKind kind) => kind switch
    {
        ChangeKind.GiveHero => HistoryKind.Unlocked,
        ChangeKind.TakeHero => HistoryKind.Locked,
        ChangeKind.TakeItem => HistoryKind.Taken,
        ChangeKind.GiveHeroPick or ChangeKind.GiveItem or ChangeKind.GiveNamedItem => HistoryKind.Granted,
        _ => throw new ArgumentOutOfRangeException(nameof(kind), kind, null),
    };

    /// <summary>Why it was not done.</summary>
    public static string Tell(ChangeAnswer answer) => answer switch
    {
        ChangeAnswer.Worn => "A hero wears it",
        ChangeAnswer.Last => "It is their only hero",
        ChangeAnswer.NotThere => "They do not have it",
        ChangeAnswer.Owned => "They have it already",
        ChangeAnswer.Full => "They have no room for it",
        _ => "The game has no such hero or item",
    };
}
