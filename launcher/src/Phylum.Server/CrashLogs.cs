using System.Globalization;
using Phylum.Launcher.Infrastructure;
using Phylum.Launcher.Infrastructure.Logs;

namespace Phylum.Server;

/// <summary>Keeps the game server's log after a crash. It would be gone with the second start: only one old log is kept beside the new one.</summary>
internal sealed class CrashLogs(LauncherFolders folders, TimeProvider clock)
{
    private const string Start = "crash-";
    private const int Most = 10;

    public void Keep()
    {
        var log = Path.Combine(folders.Logs, "server.log");
        if (!File.Exists(log))
        {
            return;
        }
        LogCutter.CopyEnd(log, Path.Combine(folders.Logs, Start + clock.GetUtcNow().ToString("yyyyMMdd-HHmmss", CultureInfo.InvariantCulture) + ".log"));
        foreach (var old in Directory.GetFiles(folders.Logs, Start + "*.log").Order(StringComparer.Ordinal).SkipLast(Most))
        {
            File.Delete(old);
        }
    }
}
