namespace Phylum.Launcher.Infrastructure.Logs;

/// <summary>
/// Keeps the game server's log from filling the disk: it starts anew only when the game server does, and that may be months away.
/// On a full disk no progress could be saved.
/// </summary>
internal static class LogCutter
{
    internal const long Most = 20 * 1024 * 1024;

    public static readonly TimeSpan Every = TimeSpan.FromSeconds(10);

    /// <summary>The end of it stays in a file beside it. The game server has the log open and goes on at its new end.</summary>
    /// <exception cref="IOException">Such as a full disk.</exception>
    public static void Cut(LauncherFolders folders)
    {
        var log = new FileInfo(Path.Combine(folders.Logs, "server.log"));
        if (log.Exists && log.Length > Most)
        {
            try
            {
                CopyEnd(log.FullName, Path.Combine(folders.Logs, "server-earlier.log"));
            }
            finally
            {
                // Without a copy as well: on a full disk there is no room for one, and this is what makes room
                using var emptied = new FileStream(log.FullName, FileMode.Truncate, FileAccess.Write, FileShare.ReadWrite);
            }
        }
    }

    /// <summary>The last five megabytes: the cause of a fault is at the end.</summary>
    public static void CopyEnd(string log, string copy)
    {
        const long Kept = 5 * 1024 * 1024;
        using var from = new FileStream(log, FileMode.Open, FileAccess.Read, FileShare.ReadWrite);
        using var to = new FileStream(copy, FileMode.Create, FileAccess.Write);
        from.Seek(Math.Max(0, from.Length - Kept), SeekOrigin.Begin);
        from.CopyTo(to);
    }
}
