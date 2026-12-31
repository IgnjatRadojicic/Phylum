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

    public async Task<bool> FitsAsync(GameInstallation game, CancellationToken cancellation) =>
        File.Exists(path) && await File.ReadAllTextAsync(path, cancellation) == TextFor(game);

    public Task WriteAsync(GameInstallation game, CancellationToken cancellation) =>
        File.WriteAllTextAsync(path, TextFor(game), cancellation);

    public void Write(GameInstallation game) => File.WriteAllText(path, TextFor(game));

    private string TextFor(GameInstallation game) => string.Join('\n', Packages
        .Select(name => new FileInfo(Path.Combine(game.Folder, "Data", name + ".package")))
        .Select(file => file.Exists ? FormattableString.Invariant($"{file.Name} {file.Length} {file.LastWriteTimeUtc:O}") : $"{file.Name} is missing")
        .Prepend($"form {form} of {game.Version}"));
}
