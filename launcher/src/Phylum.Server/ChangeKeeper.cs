using Microsoft.Extensions.Hosting;
using Microsoft.Extensions.Logging;
using Phylum.Fleets;
using Phylum.Server.Accounts;

namespace Phylum.Server;

/// <summary>Tries again what could not be given or taken at once, such as while the player was in a level. For whoever is not here it waits for the next sign-in.</summary>
internal sealed partial class ChangeKeeper(ChangeBook book, SaveVault vault, TimeProvider clock, ILogger<ChangeKeeper> logger) : BackgroundService
{
    private static readonly TimeSpan Every = TimeSpan.FromSeconds(10);

    protected override async Task ExecuteAsync(CancellationToken stop)
    {
        try
        {
            using var timer = new PeriodicTimer(Every, clock);
            while (await timer.WaitForNextTickAsync(stop))
            {
                await TryAsync(stop);
            }
        }
        catch (OperationCanceledException)
        {
            // The program ends
        }
    }

    internal async Task TryAsync(CancellationToken cancellation)
    {
        try
        {
            // Side by side: a fleet that hangs must not keep those in the others waiting
            await Task.WhenAll((await book.WaitingAsync(cancellation)).Select(vault.CarryOutAsync));
        }
#pragma warning disable CA1031  // Such as a database that is away: PostgreSQL's says that in more than one way
        catch (Exception fault) when (!cancellation.IsCancellationRequested)
        {
            LogFailed(fault);
        }
#pragma warning restore CA1031
    }

    [LoggerMessage(LogLevel.Warning, "What waits for players could not be looked up")]
    private partial void LogFailed(Exception fault);
}
