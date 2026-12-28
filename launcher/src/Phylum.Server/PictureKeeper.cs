using Microsoft.Extensions.Hosting;
using Microsoft.Extensions.Logging;
using Phylum.Launcher.Infrastructure.Profiles;

namespace Phylum.Server;

/// <summary>
/// Clears away the pictures of looks that no hero has any more. Each edit of a hero leaves two, and nothing else would ever remove them.
/// </summary>
internal sealed partial class PictureKeeper(LeftoverPictures pictures, TimeProvider clock, ILogger<PictureKeeper> logger) : BackgroundService
{
    /// <summary>A hero may be edited at this very moment: its pictures are there before its save is. And a look of yesterday may be in somebody's backup.</summary>
    internal static readonly TimeSpan StaysAtLeast = TimeSpan.FromDays(7);

    private static readonly TimeSpan Every = TimeSpan.FromDays(1), AfterStart = TimeSpan.FromMinutes(5);

    protected override async Task ExecuteAsync(CancellationToken stop)
    {
        try
        {
            await Task.Delay(AfterStart, clock, stop);
            using var timer = new PeriodicTimer(Every, clock);
            do
            {
                try
                {
                    LogCleared(await pictures.ClearAsync(StaysAtLeast, stop));
                }
                catch (Exception fault) when (fault is IOException or UnauthorizedAccessException or InvalidDataException)
                {
                    LogFailed(fault);  // Nothing is lost by that. Tomorrow again
                }
            }
            while (await timer.WaitForNextTickAsync(stop));
        }
        catch (OperationCanceledException)
        {
            // The program ends
        }
    }

    [LoggerMessage(LogLevel.Information, "{Count} pictures of looks that no hero has any more were cleared away")]
    private partial void LogCleared(int count);

    [LoggerMessage(LogLevel.Warning, "The pictures of heroes could not be cleared up")]
    private partial void LogFailed(Exception fault);
}
