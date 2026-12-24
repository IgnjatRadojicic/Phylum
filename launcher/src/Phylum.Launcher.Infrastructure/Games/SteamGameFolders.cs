using Phylum.Launcher.Application.Games;
using Phylum.Launcher.Domain.Games;

namespace Phylum.Launcher.Infrastructure.Games;

/// <summary>Looks for the game in every library of every Steam on this computer.</summary>
internal sealed class SteamGameFolders(SteamLibraries libraries) : IGameFolders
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

    /// <summary>The demo and the full game both install into this folder.</summary>
    public Task<IReadOnlyList<string>> SuggestAsync(CancellationToken cancellation) => Task.FromResult<IReadOnlyList<string>>(
        [.. libraries.List().Select(library => Path.Combine(library.Path, "steamapps", "common", "Darkspore")).Distinct()]);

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
}
