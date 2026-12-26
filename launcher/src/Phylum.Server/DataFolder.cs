using Phylum.Launcher.Infrastructure;

namespace Phylum.Server;

internal static class DataFolder
{
    /// <summary>Where the server lives when systemd runs it (phylum-server.service). Orders come without systemd's word for it.</summary>
    private const string OfTheService = "/var/lib/phylum";

    /// <summary>PHYLUM_DATA names one. Else it is the one that systemd made for us, or one in the user's home.</summary>
    public static LauncherFolders Find()
    {
        var chosen = Environment.GetEnvironmentVariable("PHYLUM_DATA") is { Length: > 0 } named ? named
            : Environment.GetEnvironmentVariable("STATE_DIRECTORY") is { Length: > 0 } given ? given
            : Directory.Exists(OfTheService) ? OfTheService
            : Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "PhylumServer");
        var data = Path.GetFullPath(chosen);
        var programs = Environment.GetEnvironmentVariable("PHYLUM_PROGRAMS") is { Length: > 0 } other ? Path.GetFullPath(other) : AppContext.BaseDirectory;
        return new LauncherFolders(data, Path.Combine(data, "server"), programs);
    }
}
