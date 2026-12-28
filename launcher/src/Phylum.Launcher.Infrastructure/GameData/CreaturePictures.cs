using System.Buffers.Binary;
using AssetData.Parser;
using Phylum.Launcher.Domain.Games;

namespace Phylum.Launcher.Infrastructure.GameData;

/// <summary>The game's own pictures of heroes and enemies, with 128 x 128 pixels, by the asset number in the creature's noun.</summary>
internal sealed class CreaturePictures : IDisposable
{
    private const uint PictureType = 0x2F7D0004;
    private const uint LabelType = 0x030BDEE3;
    private const uint SmallPictures = 0x40626200;

    private readonly GamePackage _package;
    private readonly Dictionary<uint, DbpfEntry> _pictures;

    /// <exception cref="InvalidDataException">The package is damaged.</exception>
    public CreaturePictures(GameInstallation game)
    {
        _package = GamePackage.Open(game, "PreBaked");
        var pictures = _package.OfType(PictureType).Where(entry => entry.Key.GroupId == SmallPictures).ToLookup(entry => entry.Key.InstanceId);
        _pictures = _package.OfType(LabelType).Where(entry => entry.Key.GroupId == SmallPictures && pictures.Contains(entry.Key.InstanceId))
            .ToDictionary(label => BinaryPrimitives.ReadUInt32BigEndian(_package.Read(label).AsSpan(8)), label => pictures[label.Key.InstanceId].Last());
    }

    public IEnumerable<uint> Creatures => _pictures.Keys;

    /// <returns>A PNG, or null if there is none.</returns>
    public byte[]? Read(uint creature) => _pictures.TryGetValue(creature, out var entry) ? _package.Read(entry) : null;

    public void Dispose() => _package.Dispose();
}
