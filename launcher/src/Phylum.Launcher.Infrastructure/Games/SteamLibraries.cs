using System.Text.RegularExpressions;

namespace Phylum.Launcher.Infrastructure.Games;

/// <summary>The folders that Steam installs into. There can be several, on other disks as well.</summary>
public sealed partial class SteamLibraries(ISteamFolders steam)
{
    /// <summary>Each with the Steam that it belongs to. They need not exist.</summary>
    public IEnumerable<(string Steam, string Path)> List()
    {
        foreach (var folder in steam.List())
        {
            yield return (folder, folder);
            var list = Path.Combine(folder, "steamapps", "libraryfolders.vdf");
            if (File.Exists(list))
            {
                foreach (Match match in LibraryPath().Matches(File.ReadAllText(list)))
                {
                    yield return (folder, match.Groups[1].Value.Replace(@"\\", @"\", StringComparison.Ordinal));
                }
            }
        }
    }

    [GeneratedRegex("""
        "path"\s+"([^"]+)"
        """)]
    private static partial Regex LibraryPath();
}
