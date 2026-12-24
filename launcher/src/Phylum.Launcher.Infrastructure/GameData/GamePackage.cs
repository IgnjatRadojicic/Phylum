using AssetData.Parser;
using Phylum.Launcher.Domain.Games;

namespace Phylum.Launcher.Infrastructure.GameData;

/// <summary>One of the .package files in the game's Data folder. Not for several threads at once.</summary>
internal sealed class GamePackage : IDisposable
{
    private readonly DbpfReader _reader;
    private readonly string _name;

    private GamePackage(DbpfReader reader, string name) => (_reader, _name) = (reader, name);

    public IReadOnlyList<DbpfEntry> Entries => _reader.Entries;

    /// <exception cref="InvalidDataException">It is damaged.</exception>
    public static GamePackage Open(GameInstallation game, string name)
    {
        try
        {
            return new GamePackage(new DbpfReader(Path.Combine(game.Folder, "Data", name + ".package")), name);
        }
        catch (EndOfStreamException fault)
        {
            throw new InvalidDataException($"{name}.package ends too early.", fault);
        }
    }

    /// <summary>The names in the order of the entries, such as "ZelemBoss.Phase".</summary>
    public IEnumerable<string> ListAssets() => _reader.ListAssets();

    public IEnumerable<DbpfEntry> OfType(uint type) => Entries.Where(entry => entry.Key.TypeId == type);

    /// <exception cref="InvalidDataException">It is damaged.</exception>
    public byte[] Read(DbpfEntry entry) =>
        _reader.ReadEntry(entry) ?? throw new InvalidDataException($"{_name}.package is damaged at {entry.Key}.");

    public void Dispose() => _reader.Dispose();
}
