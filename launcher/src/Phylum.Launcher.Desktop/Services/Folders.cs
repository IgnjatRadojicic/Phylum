using Phylum.Launcher.Infrastructure;

namespace Phylum.Launcher.Desktop.Services;

internal static class Folders
{
    /// <summary>The user's own data folder, or the one that PHYLUM_DATA names (for trying things out).</summary>
    public static LauncherFolders Find()
    {
        var data = Environment.GetEnvironmentVariable("PHYLUM_DATA") is { Length: > 0 } chosen
            ? Path.GetFullPath(chosen)
            : Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "Phylum");
        return new LauncherFolders(data, Path.Combine(data, "server", "storage", "user"));
    }
}
