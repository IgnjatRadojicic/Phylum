using Microsoft.EntityFrameworkCore;
using Microsoft.Extensions.Hosting;
using Microsoft.Extensions.Logging;

namespace Phylum.Server.Accounts;

/// <summary>
/// Writes down who is here and for how long. It looks again and again and does not wait for a goodbye: a visit that ends with a crash is right
/// all the same, but for the time since the last look.
/// </summary>
internal sealed partial class VisitKeeper(OpenedDoor opened, AccountStore store, TimeProvider clock, ILogger<VisitKeeper> logger) : BackgroundService
{
    /// <summary>When somebody was online says a lot about them. The hours in all stay.</summary>
    internal static readonly TimeSpan Kept = TimeSpan.FromDays(90);

    private static readonly TimeSpan Every = TimeSpan.FromSeconds(30), ClearEvery = TimeSpan.FromHours(1);

    /// <summary>The visits that go on, by the player's name in capitals.</summary>
    private readonly Dictionary<string, long> _running = [];
    private DateTime _cleared;

    protected override async Task ExecuteAsync(CancellationToken stop)
    {
        using var timer = new PeriodicTimer(Every, clock);
        try
        {
            while (await timer.WaitForNextTickAsync(stop))
            {
                try
                {
                    await LookAsync(stop);
                }
#pragma warning disable CA1031  // Such as a database that is away: PostgreSQL's says that in more than one way. Nobody loses their game for this
                catch (Exception fault) when (!stop.IsCancellationRequested)
                {
                    LogFailed(fault);  // The next look counts the time since the last one
                }
#pragma warning restore CA1031
            }
        }
        catch (OperationCanceledException)
        {
            // The program ends
        }
    }

    internal async Task LookAsync(CancellationToken cancellation)
    {
        var here = (opened.Now?.Fleets ?? []).SelectMany(fleet => fleet.Players.Select(name => (Key: name.ToUpperInvariant(), fleet.Name))).DistinctBy(one => one.Key).ToDictionary(one => one.Key, one => one.Name);
        var now = clock.GetUtcNow().UtcDateTime;
        using var change = await store.ChangeAsync(cancellation);
        await using var db = store.Open();
        if (now - _cleared >= ClearEvery)
        {
            var oldest = now - Kept;
            await db.Visits.Where(visit => visit.Until < oldest).ExecuteDeleteAsync(cancellation);
            _cleared = now;
        }
        var (names, running) = (here.Keys.ToList(), _running.Values.ToList());
        var accounts = await db.Accounts.Where(one => names.Contains(one.NameKey)).ToListAsync(cancellation);
        var visits = await db.Visits.Where(visit => running.Contains(visit.Id)).ToDictionaryAsync(visit => visit.Id, cancellation);
        var going = new List<(string Key, Visit Visit)>();
        foreach (var account in accounts)
        {
            var fleet = here[account.NameKey];
            var visit = _running.TryGetValue(account.NameKey, out var id) ? visits.GetValueOrDefault(id) : null;
            if (visit is not null)
            {
                account.OnlineSeconds += Math.Max(0, (long)(now - visit.Until).TotalSeconds);
                visit.Until = now;
            }
            if (visit?.Fleet != fleet)
            {
                db.Visits.Add(visit = new Visit { AccountId = account.Id, Fleet = fleet, From = now, Until = now });
            }
            account.LastSeenAt = now;
            going.Add((account.NameKey, visit));
        }
        await db.SaveChangesAsync(cancellation);
        _running.Clear();
        foreach (var (key, visit) in going)
        {
            _running.Add(key, visit.Id);  // A new one has its number only now
        }
    }

    [LoggerMessage(LogLevel.Warning, "Who is here could not be written down")]
    private partial void LogFailed(Exception fault);
}
