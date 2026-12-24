using Phylum.Launcher.Domain.Games;

namespace Phylum.Launcher.Infrastructure.GameData;

/// <summary>
/// A small file that is written last and says that the rest is complete. It lies among the data, so it goes when the
/// data goes.
/// </summary>
/// <param name="form">Raised whenever the launcher writes the data differently, so that players get the new form.</param>
internal sealed class DataMark(string path, int form)
{
    public async Task<bool> FitsAsync(GameInstallation game, CancellationToken cancellation) =>
        File.Exists(path) && await File.ReadAllTextAsync(path, cancellation) == TextFor(game);

    public Task WriteAsync(GameInstallation game, CancellationToken cancellation) =>
        File.WriteAllTextAsync(path, TextFor(game), cancellation);

    private string TextFor(GameInstallation game) => $"form {form} of {game.Version}";
}
