using Phylum.Launcher.Infrastructure;

namespace Phylum.Launcher.Desktop.Services;

internal static class Folders
{
    /// <summary>
    /// The user's own data folder and the launcher's program folder. PHYLUM_DATA and PHYLUM_PROGRAMS name others, for
    /// trying things out.
    /// </summary>
    public static LauncherFolders Find()
    {
        var data = Environment.GetEnvironmentVariable("PHYLUM_DATA") is { Length: > 0 } chosen
            ? Path.GetFullPath(chosen)
            : Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "Phylum");
        var programs = Environment.GetEnvironmentVariable("PHYLUM_PROGRAMS") is { Length: > 0 } other ? Path.GetFullPath(other) : AppContext.BaseDirectory;
        return new LauncherFolders(data, Path.Combine(data, "server"), programs);
    }
}
