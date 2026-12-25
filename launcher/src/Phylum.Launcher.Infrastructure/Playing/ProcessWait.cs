using System.Diagnostics;

namespace Phylum.Launcher.Infrastructure.Playing;

internal static class ProcessWait
{
    /// <summary>Gives a program time to end by itself, and ends it by force after that.</summary>
    /// <returns>Whether it ended by itself.</returns>
    public static async Task<bool> EndWithinAsync(this Process process, TimeSpan time, CancellationToken cancellation = default)
    {
        using var limit = CancellationTokenSource.CreateLinkedTokenSource(cancellation);
        limit.CancelAfter(time);
        try
        {
            await process.WaitForExitAsync(limit.Token);
            return true;
        }
        catch (OperationCanceledException) when (!cancellation.IsCancellationRequested)
        {
            process.Kill(entireProcessTree: true);
            await process.WaitForExitAsync(CancellationToken.None);
            return false;
        }
    }
}
