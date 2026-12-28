using Microsoft.Extensions.Hosting;
using Microsoft.Extensions.Logging;
using Phylum.Launcher.Infrastructure;
using Phylum.Launcher.Infrastructure.Logs;

namespace Phylum.Server;

/// <inheritdoc cref="LogCutter"/>
internal sealed partial class LogLimit(LauncherFolders folders, TimeProvider clock, ILogger<LogLimit> logger) : BackgroundService
{
    protected override async Task ExecuteAsync(CancellationToken stop)
    {
        using var timer = new PeriodicTimer(LogCutter.Every, clock);
        try
        {
            while (await timer.WaitForNextTickAsync(stop))
            {
                try
                {
                    LogCutter.Cut(folders);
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

    [LoggerMessage(LogLevel.Warning, "The game server's log has grown large and could not be cut")]
    private partial void LogFailed(Exception fault);
}
