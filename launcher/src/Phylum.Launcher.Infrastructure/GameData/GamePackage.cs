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

    /// <summary>The names in the order of the entries, such as "ZelemBoss.Phase". They become files, so none may lead to another folder.</summary>
    /// <exception cref="InvalidDataException">One would.</exception>
    public IEnumerable<string> ListAssets() => _reader.ListAssets().Select(name => name.AsSpan().ContainsAny('/', '\\', ':')
        ? throw new InvalidDataException($"{_name}.package has an asset with a wrong name.") : name);

    public IEnumerable<DbpfEntry> OfType(uint type) => Entries.Where(entry => entry.Key.TypeId == type);

    /// <exception cref="InvalidDataException">It is damaged.</exception>
    public byte[] Read(DbpfEntry entry) =>
        _reader.ReadEntry(entry) ?? throw new InvalidDataException($"{_name}.package is damaged at {entry.Key}.");

    /// <exception cref="InvalidDataException">It is damaged, or has no such asset.</exception>
    public byte[] Read(ResourceKey key) => Entries.Where(entry => entry.Key == key).Select(entry => (DbpfEntry?)entry).FirstOrDefault() is { } found ? Read(found)
        : throw new InvalidDataException($"{_name}.package has no {key}.");

    public void Dispose() => _reader.Dispose();
}
