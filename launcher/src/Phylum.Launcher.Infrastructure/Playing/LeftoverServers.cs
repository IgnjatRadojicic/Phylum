using System.Diagnostics;
using Microsoft.Extensions.Logging;

namespace Phylum.Launcher.Infrastructure.Playing;

internal sealed partial class LeftoverServers(LauncherFolders folders, IPlatformPrograms platform, ILogger<LeftoverServers> logger)
{
    private static readonly TimeSpan SaveTime = TimeSpan.FromSeconds(60);

    private readonly string _program = Path.Combine(folders.Server, platform.ServerName);

    /// <summary>A launcher that crashed leaves its server running, so that the game could go on. Now it has to save and end.</summary>
    public async Task CloseAsync(CancellationToken cancellation)
    {
        foreach (var process in Process.GetProcesses())
        {
            using (process)
            {
                if (!IsOurs(process))
                {
                    continue;
                }
                LogLeftover(process.Id);
                platform.AskToEnd(process);
                await process.EndWithinAsync(SaveTime, cancellation);
            }
        }
    }

    // By its file, not its name: another recap_server on this computer is none of our business
    private bool IsOurs(Process process)
    {
        try
        {
            return process.ProcessName.StartsWith("recap_server", StringComparison.Ordinal)
                && string.Equals(process.MainModule?.FileName, _program, OperatingSystem.IsWindows() ? StringComparison.OrdinalIgnoreCase : StringComparison.Ordinal);
        }
        catch (Exception fault) when (fault is InvalidOperationException or System.ComponentModel.Win32Exception)
        {
            return false;  // Ended just now, or another user's
        }
    }

    [LoggerMessage(LogLevel.Warning, "Closing a server that was left running, process {Id}")]
    private partial void LogLeftover(int id);
}
