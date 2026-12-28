using AssetData.Parser;
using Phylum.Launcher.Domain.Games;

namespace Phylum.Launcher.Infrastructure.GameData;

/// <summary>The pictures of the game's own interface, by the hash of their name.</summary>
internal sealed class InterfacePictures : IDisposable
{
    private const uint PictureType = 0x2F7D0004;

    private readonly GamePackage _package;
    private readonly Dictionary<(uint Group, uint Name), DbpfEntry> _pictures = [];

    /// <exception cref="InvalidDataException">The package is damaged.</exception>
    public InterfacePictures(GameInstallation game)
    {
        _package = GamePackage.Open(game, "UI");
        foreach (var entry in _package.OfType(PictureType))
        {
            _pictures[(entry.Key.GroupId, entry.Key.InstanceId)] = entry;
        }
    }

    /// <returns>A PNG, or null if there is none.</returns>
    public byte[]? Find(uint group, uint name) => _pictures.TryGetValue((group, name), out var entry) ? _package.Read(entry) : null;

    public void Dispose() => _package.Dispose();
}
