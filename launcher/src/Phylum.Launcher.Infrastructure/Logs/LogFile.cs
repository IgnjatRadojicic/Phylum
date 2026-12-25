namespace Phylum.Launcher.Infrastructure.Logs;

internal static class LogFile
{
    /// <summary>Keeps the last log beside the new one: after a crash, the player starts again first and reports later.</summary>
    /// <returns>Where the new one goes.</returns>
    public static string StartNew(string folder, string name)
    {
        Directory.CreateDirectory(folder);
        var path = Path.Combine(folder, name + ".log");
        if (File.Exists(path))
        {
            File.Move(path, Path.Combine(folder, name + ".previous.log"), overwrite: true);
        }
        return path;
    }
}
