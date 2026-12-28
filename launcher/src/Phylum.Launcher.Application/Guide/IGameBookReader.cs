using Phylum.Launcher.Domain.Guide;

namespace Phylum.Launcher.Application.Guide;

public interface IGameBookReader
{
    /// <returns>Null as long as there is no game, or the setup has not unpacked it yet.</returns>
    /// <exception cref="InvalidDataException">The game's texts are damaged.</exception>
    Task<GameBook?> ReadAsync(CancellationToken cancellation = default);
}
