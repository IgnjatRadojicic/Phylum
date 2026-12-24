using System.Runtime.Versioning;
using Phylum.Launcher.Infrastructure.Games;

namespace Phylum.Launcher.Linux;

/// <summary>Steam lies in the user's home folder. Where exactly depends on how it was installed.</summary>
[SupportedOSPlatform("linux")]
internal sealed class HomeSteamFolders : ISteamFolders
{
    private static readonly string[] Places =
    [
        ".local/share/Steam",
        ".steam/steam",
        ".var/app/com.valvesoftware.Steam/.local/share/Steam",  // Flatpak
        "snap/steam/common/.local/share/Steam",
    ];

    public IEnumerable<string> List()
    {
        var home = Environment.GetFolderPath(Environment.SpecialFolder.UserProfile);
        return Places.Select(place => Path.Combine(home, place));
    }
}
