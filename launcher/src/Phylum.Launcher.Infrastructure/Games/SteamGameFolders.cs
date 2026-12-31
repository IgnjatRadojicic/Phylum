using System.Globalization;
using System.Text.RegularExpressions;
using Phylum.Launcher.Application.Games;
using Phylum.Launcher.Domain.Games;

namespace Phylum.Launcher.Infrastructure.Games;

/// <summary>Looks for the game in every library of every Steam on this computer.</summary>
internal sealed partial class SteamGameFolders(SteamLibraries libraries) : IGameFolders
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

    /// <summary>Steam's numbers for the full game and for the demo. Both install into the same folder.</summary>
    private static readonly string[] Apps = ["99890", "102830"];

    private static readonly string[] EaFolders = ["Electronic Arts", "Origin Games", "EA Games"];

    /// <summary>In Steam's note about an app, the bit that says it is all there.</summary>
    private const int Installed = 4;

    /// <summary>Leaves out a game that Steam is still downloading: its files may be there before they are complete.</summary>
    public Task<IReadOnlyList<string>> SuggestAsync(CancellationToken cancellation) => Task.FromResult<IReadOnlyList<string>>([.. FromSteam()]);

    public Task<IReadOnlyList<string>> SuggestForLaterAsync(CancellationToken cancellation) => Task.FromResult<IReadOnlyList<string>>([.. FromSteam(), .. FromEA()]);

    private IEnumerable<string> FromSteam() => [.. libraries.List().Where(library => !IsUnfinished(library.Path)).Select(library => Path.Combine(library.Path, "steamapps", "common", "Darkspore")).Distinct()];

    /// <summary>Where the setup of EA, Origin and the EA app put it. On Linux there are no such folders.</summary>
    private static IEnumerable<string> FromEA() => new[] { Environment.SpecialFolder.ProgramFilesX86, Environment.SpecialFolder.ProgramFiles }
        .Select(Environment.GetFolderPath).Where(programs => programs.Length > 0)
        .SelectMany(programs => EaFolders.Select(shop => Path.Combine(programs, shop, "Darkspore")));

    private static bool IsUnfinished(string library) => Apps
        .Select(app => Path.Combine(library, "steamapps", $"appmanifest_{app}.acf"))
        .Where(File.Exists)
        .Select(note => State().Match(File.ReadAllText(note)))
        .Any(state => state.Success && (int.Parse(state.Groups[1].Value, CultureInfo.InvariantCulture) & Installed) == 0);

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

    [GeneratedRegex("""
        "StateFlags"\s+"(\d{1,9})"
        """)]
    private static partial Regex State();
}
