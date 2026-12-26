using System.Diagnostics;
using Microsoft.Extensions.Logging;
using Phylum.Launcher.Infrastructure.Files;

namespace Phylum.Launcher.Infrastructure.Playing;

internal sealed partial class LeftoverServers(LauncherFolders folders, IPlatformPrograms platform, ILogger<LeftoverServers> logger)
{
    private static readonly TimeSpan SaveTime = TimeSpan.FromSeconds(60);

    /// <summary>A launcher that crashed leaves its server running, so that the game could go on. Now it has to save and end.</summary>
    public async Task CloseAsync(CancellationToken cancellation)
    {
        // The system tells the real path of a program, and ours may lead through a link, such as from /home to /var/home
        var program = RealPath.Of(Path.Combine(folders.Server, platform.ServerName));
        foreach (var process in Process.GetProcesses())
        {
            using (process)
            {
                if (!IsOurs(process, program))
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
    private static bool IsOurs(Process process, string program)
    {
        try
        {
            return process.ProcessName.StartsWith("recap_server", StringComparison.Ordinal)
                && process.MainModule?.FileName is { } file
                && string.Equals(RealPath.Of(file), program, OperatingSystem.IsWindows() ? StringComparison.OrdinalIgnoreCase : StringComparison.Ordinal);
        }
        catch (Exception fault) when (fault is InvalidOperationException or System.ComponentModel.Win32Exception)
        {
            return false;  // Ended just now, or another user's
        }
    }

    [LoggerMessage(LogLevel.Warning, "Closing a server that was left running, process {Id}")]
    private partial void LogLeftover(int id);
}
