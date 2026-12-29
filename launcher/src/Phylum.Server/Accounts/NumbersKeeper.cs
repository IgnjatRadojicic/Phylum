using System.Collections.Concurrent;
using Microsoft.EntityFrameworkCore;
using Microsoft.Extensions.Hosting;
using Microsoft.Extensions.Logging;
using Phylum.Fleets;
using Phylum.Launcher.Application.Profiles;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Launcher.Infrastructure;
using Phylum.Launcher.Infrastructure.Profiles;

namespace Phylum.Server.Accounts;

/// <summary>
/// Keeps a copy of each player's main numbers in the database, so that hundreds can be sorted without opening hundreds of files. The saves
/// stay what counts: nothing is ever read back from here into the game.
/// </summary>
internal sealed partial class NumbersKeeper(SaveVault vault, ISaveStore saves, LauncherFolders folders, AccountStore store, TimeProvider clock, ILogger<NumbersKeeper> logger) : BackgroundService
{
    private const int AtOnce = 100;

    /// <summary>A save comes back often while somebody plays, and only the last one matters.</summary>
    private static readonly TimeSpan Every = TimeSpan.FromSeconds(5);

    private readonly ConcurrentDictionary<SaveKey, SaveNumbers> _news = [];

    public override Task StartAsync(CancellationToken cancellationToken)
    {
        vault.Stored += Note;
        return base.StartAsync(cancellationToken);
    }

    /// <summary>It is stopped after the door, which gets everybody's last progress before it closes.</summary>
    public override async Task StopAsync(CancellationToken cancellationToken)
    {
        await base.StopAsync(cancellationToken);
        vault.Stored -= Note;
        await TryAsync(WriteAsync, cancellationToken);
    }

    protected override async Task ExecuteAsync(CancellationToken stop)
    {
        try
        {
            await TryAsync(CatchUpAsync, stop);
            using var timer = new PeriodicTimer(Every, clock);
            while (await timer.WaitForNextTickAsync(stop))
            {
                await TryAsync(WriteAsync, stop);
            }
        }
        catch (OperationCanceledException)
        {
            // The program ends
        }
    }

    private void Note(SaveKey save, SaveNumbers numbers) => _news[save] = numbers;

    private async Task TryAsync(Func<CancellationToken, Task> what, CancellationToken cancellation)
    {
        try
        {
            await what(cancellation);
        }
#pragma warning disable CA1031  // Such as a database that is away: PostgreSQL's says that in more than one way. These are only copies, and must never end the server
        catch (Exception fault) when (!cancellation.IsCancellationRequested)
        {
            LogFailed(fault);
        }
#pragma warning restore CA1031
    }

    /// <summary>Those from before there was this copy, and those whose save changed while we were killed.</summary>
    internal async Task CatchUpAsync(CancellationToken cancellation)
    {
        List<(string Save, DateTime? TakenAt)> all;
        await using (var db = store.Open())
        {
            all = [.. (await db.Accounts.Select(one => new { one.Save, // Without a hero it may be from before that was written down
                TakenAt = one.Numbers!.Hero == null ? null : (DateTime?)one.Numbers.TakenAt }).ToListAsync(cancellation)).Select(one => (one.Save, one.TakenAt))];
        }
        foreach (var (text, takenAt) in all)
        {
            try
            {
                // The time of a file that is not there is long ago
                if (SaveKey.TryCreate(text, out var save) && File.GetLastWriteTimeUtc(Path.Combine(folders.Saves, text + ".xml")) > (takenAt ?? DateTime.UnixEpoch)
                    && await saves.ReadAsync(save, cancellation) is { } content && ServerSave.Read(content) is { } user)
                {
                    _news.TryAdd(save, SaveNumbers.Of(user));  // Not over one that has come back meanwhile
                }
            }
            catch (Exception fault) when (fault is InvalidDataException or IOException or UnauthorizedAccessException)
            {
                LogDamaged(fault, text);  // Theirs alone. The others go on
            }
            if (_news.Count >= AtOnce)
            {
                await WriteAsync(cancellation);
            }
        }
        await WriteAsync(cancellation);
    }

    internal async Task WriteAsync(CancellationToken cancellation)
    {
        var news = _news.ToArray();
        if (news.Length == 0)
        {
            return;
        }
        var now = clock.GetUtcNow().UtcDateTime;
        using var change = await store.ChangeAsync(cancellation);
        await using var db = store.Open();
        var keys = news.Select(one => one.Key.Value).ToList();
        var accounts = await db.Accounts.Include(one => one.Numbers).Where(one => keys.Contains(one.Save)).ToDictionaryAsync(one => one.Save, cancellation);
        foreach (var (save, numbers) in news)
        {
            if (accounts.TryGetValue(save.Value, out var account))
            {
                (account.Numbers ??= new Numbers()).Take(numbers, now);
            }
        }
        await db.SaveChangesAsync(cancellation);
        foreach (var one in news)
        {
            _news.TryRemove(one);  // Only if it is still the same: a newer one waits for the next time
        }
    }

    [LoggerMessage(LogLevel.Error, "The save {Save} cannot be read, so its player has no numbers")]
    private partial void LogDamaged(Exception fault, string save);

    [LoggerMessage(LogLevel.Warning, "The players' numbers could not be written down")]
    private partial void LogFailed(Exception fault);
}
