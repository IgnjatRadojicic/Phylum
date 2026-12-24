using System.Text.RegularExpressions;
using Phylum.Launcher.Application.Games;
using Phylum.Launcher.Domain.Games;

namespace Phylum.Launcher.Infrastructure.Games;

/// <summary>Looks for the game in every library of every Steam on this computer.</summary>
internal sealed partial class SteamGameFolders(ISteamFolders steam) : IGameFolders
{
    private const string VersionFile = "DarksporeBin/version_bin.txt";

    /// <summary>What the launcher and the server cannot do without.</summary>
    private static readonly string[] Needed =
    [
        VersionFile,
        "DarksporeBin/Darkspore.exe",
        "Data/AssetData_Binary.package",
        "Data/Levels.package",
        "Data/PreBaked.package",
        "Data/ServerData.package",
    ];

    public async Task<IReadOnlyList<string>> SuggestAsync(CancellationToken cancellation)
    {
        var libraries = new List<string>();
        foreach (var folder in steam.List())
        {
            libraries.Add(folder);
            var list = Path.Combine(folder, "steamapps", "libraryfolders.vdf");
            if (File.Exists(list))
            {
                libraries.AddRange(LibrariesIn(await File.ReadAllTextAsync(list, cancellation)));
            }
        }
        // The demo and the full game both install into this folder
        return [.. libraries.Select(library => Path.Combine(library, "steamapps", "common", "Darkspore")).Distinct()];
    }

    public async Task<GameInstallation?> ReadAsync(string folder, CancellationToken cancellation)
    {
        var path = Path.GetFullPath(folder);
        if (!Needed.All(file => File.Exists(Path.Combine(path, file))))
        {
            return null;
        }
        var version = (await File.ReadAllTextAsync(Path.Combine(path, VersionFile), cancellation)).Trim();
        return version.Length > 0 ? new GameInstallation(path, version) : null;
    }

    private static IEnumerable<string> LibrariesIn(string list) =>
        LibraryPath().Matches(list).Select(match => match.Groups[1].Value.Replace(@"\\", @"\", StringComparison.Ordinal));

    [GeneratedRegex("""
        "path"\s+"([^"]+)"
        """)]
    private static partial Regex LibraryPath();
}
