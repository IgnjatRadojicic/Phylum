using Phylum.Launcher.Infrastructure;

namespace Phylum.Server;

internal static class DataFolder
{
    /// <summary>Where the server lives in its container.</summary>
    private const string OfTheContainer = "/var/lib/phylum";

    /// <summary>PHYLUM_DATA names one. Else it is the container's, or one in the user's home.</summary>
    public static LauncherFolders Find()
    {
        var chosen = Environment.GetEnvironmentVariable("PHYLUM_DATA") is { Length: > 0 } named ? named
            : Directory.Exists(OfTheContainer) ? OfTheContainer
            : Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "PhylumServer");
        var data = Path.GetFullPath(chosen);
        var programs = Environment.GetEnvironmentVariable("PHYLUM_PROGRAMS") is { Length: > 0 } other ? Path.GetFullPath(other) : AppContext.BaseDirectory;
        return new LauncherFolders(data, Path.Combine(data, "server"), programs);
    }
}
