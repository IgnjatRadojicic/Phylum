using Microsoft.Extensions.Hosting;
using Microsoft.Extensions.Logging;
using Phylum.Launcher.Infrastructure;

namespace Phylum.Server;

/// <summary>
/// Keeps the game server's log from filling the disk: it starts anew only when the game server does, and that may be months away.
/// On a full disk no progress could be saved.
/// </summary>
internal sealed partial class LogLimit(LauncherFolders folders, TimeProvider clock, ILogger<LogLimit> logger) : BackgroundService
{
    internal const long Most = 50 * 1024 * 1024;

    private static readonly TimeSpan Every = TimeSpan.FromMinutes(10);

    protected override async Task ExecuteAsync(CancellationToken stop)
    {
        using var timer = new PeriodicTimer(Every, clock);
        try
        {
            while (await timer.WaitForNextTickAsync(stop))
            {
                try
                {
                    Cut();
                }
                catch (Exception fault) when (fault is IOException or UnauthorizedAccessException)
                {
                    LogFailed(fault);
                }
            }
        }
        catch (OperationCanceledException)
        {
            // The program ends
        }
    }

    /// <summary>The end of it stays in a file beside it. The game server has the log open and goes on at its new end.</summary>
    internal void Cut()
    {
        var log = new FileInfo(Path.Combine(folders.Logs, "server.log"));
        if (log.Exists && log.Length > Most)
        {
            CopyEnd(log.FullName, Path.Combine(folders.Logs, "server-earlier.log"));
            using var emptied = new FileStream(log.FullName, FileMode.Truncate, FileAccess.Write, FileShare.ReadWrite);
        }
    }

    /// <summary>The last five megabytes: the cause of a fault is at the end.</summary>
    internal static void CopyEnd(string log, string copy)
    {
        const long Kept = 5 * 1024 * 1024;
        using var from = new FileStream(log, FileMode.Open, FileAccess.Read, FileShare.ReadWrite);
        using var to = new FileStream(copy, FileMode.Create, FileAccess.Write);
        from.Seek(Math.Max(0, from.Length - Kept), SeekOrigin.Begin);
        from.CopyTo(to);
    }

    [LoggerMessage(LogLevel.Warning, "The game server's log has grown large and could not be cut")]
    private partial void LogFailed(Exception fault);
}
