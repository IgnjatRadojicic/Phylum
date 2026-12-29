using Microsoft.Extensions.Hosting;
using Microsoft.Extensions.Logging;
using Phylum.Fleets;
using Phylum.Launcher.Domain.Profiles;
using Phylum.Server.Accounts;

namespace Phylum.Server;

/// <summary>Tries again what could not be given or taken at once, such as while the player was in a level. For whoever is not here it waits for the next sign-in.</summary>
internal sealed partial class ChangeKeeper(ChangeBook book, SaveVault vault, TimeProvider clock, ILogger<ChangeKeeper> logger) : BackgroundService
{
    private static readonly TimeSpan Every = TimeSpan.FromSeconds(10);

    private readonly Dictionary<SaveKey, Task> _going = [];

    protected override async Task ExecuteAsync(CancellationToken stop)
    {
        try
        {
            using var timer = new PeriodicTimer(Every, clock);
            while (await timer.WaitForNextTickAsync(stop))
            {
                await StartAsync();
            }
        }
        catch (OperationCanceledException)
        {
            // The program ends, and with it what is still going on: the door needs the time to send everybody home
        }
        await Task.WhenAll(_going.Values);

        async Task StartAsync()
        {
            foreach (var save in await FindAsync(stop))
            {
                // A fleet that hangs keeps only its own players waiting
                if (!_going.TryGetValue(save, out var last) || last.IsCompleted)
                {
                    _going[save] = vault.CarryOutAsync(save, stop);
                }
            }
        }
    }

    /// <summary>Tries all of them once, and waits for that.</summary>
    internal async Task TryAsync(CancellationToken cancellation) => await Task.WhenAll((await FindAsync(cancellation)).Select(save => vault.CarryOutAsync(save, cancellation)));

    /// <returns>Those who play right now and have something waiting.</returns>
    private async Task<IReadOnlyList<SaveKey>> FindAsync(CancellationToken cancellation)
    {
        try
        {
            return [.. (await book.WaitingAsync(cancellation)).Where(vault.IsLent)];
        }
#pragma warning disable CA1031  // Such as a database that is away: PostgreSQL's says that in more than one way
        catch (Exception fault) when (!cancellation.IsCancellationRequested)
        {
            LogFailed(fault);
            return [];
        }
#pragma warning restore CA1031
    }

    [LoggerMessage(LogLevel.Warning, "What waits for players could not be looked up")]
    private partial void LogFailed(Exception fault);
}
