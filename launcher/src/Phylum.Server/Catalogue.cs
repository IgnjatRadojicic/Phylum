using Phylum.Launcher.Infrastructure.GameData;

namespace Phylum.Server;

/// <summary>What there is to give. It lies among the game's data, which a host may bring later.</summary>
/// <param name="folder">Null: this server has none.</param>
internal sealed class Catalogue(string? folder)
{
    private GameCatalogue? _read;

    /// <returns>Null as long as there is none.</returns>
    public async Task<GameCatalogue?> GetAsync(CancellationToken cancellation) => _read ??= folder is null ? null : await GameCatalogue.LoadAsync(folder, cancellation);
}
