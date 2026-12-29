using System.Linq.Expressions;
using Microsoft.EntityFrameworkCore;

namespace Phylum.Server.Accounts;

/// <summary>Looks players up for the panel. It changes nothing: that is <see cref="AccountAdmin"/>.</summary>
internal sealed class PlayerBook(AccountStore store, ServerOptions options, TimeProvider clock)
{
    private const int OnAPage = 50, MostShown = 200;

    /// <summary>What "lately" is for whoever was sent home.</summary>
    internal static readonly TimeSpan Lately = TimeSpan.FromDays(7);

    /// <param name="here">Who is here now and in which fleet, by the name in capitals.</param>
    /// <returns>How many there are of each kind, how many fit the question, and one page of them.</returns>
    public async Task<(PlayerCounts Counts, int Found, IReadOnlyList<PlayerView> Players)> FindAsync(PlayersQuestion question, IReadOnlyDictionary<string, string> here, int waiting, CancellationToken cancellation)
    {
        await using var db = store.Open();
        var now = clock.GetUtcNow().UtcDateTime;
        var names = here.Keys.ToList();
        var counts = new PlayerCounts(await CountAsync(PlayerFilter.All), await CountAsync(PlayerFilter.Here), waiting, await CountAsync(PlayerFilter.Banned), await CountAsync(PlayerFilter.Muted), await CountAsync(PlayerFilter.Kicked));

        var part = question.Search?.Trim().ToUpperInvariant() ?? "";
        var found = Of(db.Accounts.AsNoTracking(), question.Filter, names, now).Where(one => part == "" || one.NameKey.Contains(part));
        var rows = await Sort(found, question.Sort, question.IsDescending).ThenBy(one => one.NameKey)
            .Skip(Math.Clamp(question.Page, 0, 1_000_000) * OnAPage).Take(OnAPage).Select(Shown(now)).ToListAsync(cancellation);
        return (counts, await found.CountAsync(cancellation), [.. rows.Select(row => row.ToView(here))]);

        Task<int> CountAsync(PlayerFilter filter) => Of(db.Accounts, filter, names, now).CountAsync(cancellation);
    }

    /// <param name="withVisits">When somebody was online is only for admins.</param>
    /// <returns>Null if nobody has this name here.</returns>
    public async Task<PlayerPage?> ReadAsync(string name, IReadOnlyDictionary<string, string> here, bool withVisits, CancellationToken cancellation)
    {
        await using var db = store.Open();
        var now = clock.GetUtcNow().UtcDateTime;
        var upper = name.ToUpperInvariant();
        if (await db.Accounts.AsNoTracking().Include(one => one.Numbers).SingleOrDefaultAsync(one => one.NameKey == upper, cancellation) is not { } account)
        {
            return null;
        }
        var row = await db.Accounts.AsNoTracking().Where(one => one.Id == account.Id).Select(Shown(now)).SingleAsync(cancellation);
        var history = await db.History.AsNoTracking().Where(one => one.AccountId == account.Id).OrderByDescending(one => one.At).ThenByDescending(one => one.Id).Take(MostShown)
            .Select(one => new HistoryView(one.At, one.Kind.ToString(), one.By, one.Text, one.Until)).ToListAsync(cancellation);
        var visits = withVisits
            ? await db.Visits.AsNoTracking().Where(one => one.AccountId == account.Id).OrderByDescending(one => one.From).ThenByDescending(one => one.Id).Take(MostShown).Select(one => new VisitView(one.Fleet, one.From, one.Until)).ToListAsync(cancellation)
            : null;
        return new PlayerPage(options.Entry == EntryKind.Whitelist, row.ToView(here), account.CreatedAt, account.Numbers?.ToView(), history, visits);
    }

    private static IQueryable<Account> Of(IQueryable<Account> all, PlayerFilter filter, List<string> here, DateTime now)
    {
        var since = now - Lately;
        return filter switch
        {
            PlayerFilter.Here => all.Where(one => here.Contains(one.NameKey)),
            PlayerFilter.Banned => all.Where(one => one.Bans.Any(ban => ban.LiftedAt == null && (ban.Until == null || ban.Until > now))),
            PlayerFilter.Muted => all.Where(one => one.MutedUntil > now),
            PlayerFilter.Kicked => all.Where(one => one.History.Any(entry => entry.Kind == HistoryKind.Kicked && entry.At > since)),
            _ => all,
        };
    }

    private static IOrderedQueryable<Account> Sort(IQueryable<Account> players, PlayerSort sort, bool isDescending)
    {
        return sort switch
        {
            // Whoever has no save yet has level 0. The two databases put nothing at different ends
            PlayerSort.Level => By(one => (int?)one.Numbers!.Level ?? 0),
            PlayerSort.Played => By(one => (long?)(one.Numbers!.Seconds + one.Numbers.PvpSeconds) ?? 0),
            PlayerSort.Online => By(one => one.OnlineSeconds),
            PlayerSort.LastSeen => By(one => one.LastSeenAt),
            _ => By(one => one.NameKey),
        };

        IOrderedQueryable<Account> By<T>(Expression<Func<Account, T>> what) => isDescending ? players.OrderByDescending(what) : players.OrderBy(what);
    }

    private static Expression<Func<Account, Row>> Shown(DateTime now) => one => new Row(one.Name, one.NameKey, one.IsAllowed, one.LastSeenAt, one.MutedUntil > now ? one.MutedUntil : null, one.AwayUntil > now ? one.AwayUntil : null,
        // The longest, if there are several. In a database nothing can come first or last
        one.Bans.Where(ban => ban.LiftedAt == null && (ban.Until == null || ban.Until > now)).OrderBy(ban => ban.Until == null ? 0 : 1).ThenByDescending(ban => ban.Until)
            .Select(ban => new Banned(ban.Until, ban.Reason)).FirstOrDefault(),
        (int?)one.Numbers!.Level, (long?)(one.Numbers.Seconds + one.Numbers.PvpSeconds) ?? 0, one.OnlineSeconds, one.Numbers.Hero);

    private sealed record Row(string Name, string NameKey, bool IsAllowed, DateTime LastSeenAt, DateTime? MutedUntil, DateTime? AwayUntil, Banned? Ban, int? Level, long PlayedSeconds, long OnlineSeconds, string? Hero)
    {
        public PlayerView ToView(IReadOnlyDictionary<string, string> here) =>
            new(Name, here.GetValueOrDefault(NameKey), IsAllowed, LastSeenAt, Ban is not null, Ban?.Until, Ban?.Reason, MutedUntil, AwayUntil, Level, PlayedSeconds, OnlineSeconds, Hero);
    }
}
