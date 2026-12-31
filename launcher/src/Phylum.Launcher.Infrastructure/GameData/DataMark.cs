using Phylum.Launcher.Domain.Games;

namespace Phylum.Launcher.Infrastructure.GameData;

/// <summary>
/// A small file that is written last and says that the rest is complete. It lies among the data, so it goes when the
/// data goes. It knows the game's files as well: Steam can repair one while the version stays the same.
/// </summary>
/// <param name="form">Raised whenever the launcher writes the data differently, so that players get the new form.</param>
internal sealed class DataMark(string path, int form)
{
    /// <summary>All that the launcher reads.</summary>
    private static readonly string[] Packages = ["AssetData_Binary", "Levels", "PreBaked", "ServerData", "UI"];

    /// <summary>And of a later game.</summary>
    private static readonly string[] LaterPackages = ["AssetData_Binary", "Effects"];

    public async Task<bool> FitsAsync(GameInstallation game, CancellationToken cancellation, GameInstallation? later = null) =>
        File.Exists(path) && await File.ReadAllTextAsync(path, cancellation) == TextFor(game, later);

    public Task WriteAsync(GameInstallation game, CancellationToken cancellation) =>
        File.WriteAllTextAsync(path, TextFor(game), cancellation);

    public void Write(GameInstallation game, GameInstallation? later) => File.WriteAllText(path, TextFor(game, later));

    private string TextFor(GameInstallation game, GameInstallation? later = null) => string.Join('\n',
    [
        $"form {form} of {game.Version}", .. Packages.Select(name => About(game, name)),
        .. later is null ? [] : LaterPackages.Select(name => About(later, name)).Prepend($"with {later.Version}")
    ]);

    private static string About(GameInstallation game, string package)
    {
        var file = new FileInfo(Path.Combine(game.Folder, "Data", package + ".package"));
        return file.Exists ? FormattableString.Invariant($"{file.Name} {file.Length} {file.LastWriteTimeUtc:O}") : $"{file.Name} is missing";
    }
}
