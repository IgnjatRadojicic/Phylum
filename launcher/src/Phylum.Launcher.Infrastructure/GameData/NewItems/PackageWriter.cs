using AssetData.Parser;

namespace Phylum.Launcher.Infrastructure.GameData.NewItems;

/// <summary>Writes a .package file as the game reads them, with nothing in it compressed.</summary>
internal static class PackageWriter
{
    private const int HeaderSize = 96;
    private const uint Magic = 0x46504244; // "DBPF"
    private const uint IsPlain = 0x80000000;

    /// <summary>The file is complete or not there at all: the game opens everything in its folder that is called .package.</summary>
    public static void Write(string path, IReadOnlyCollection<PackageFile> files)
    {
        var half = path + ".new";
        try
        {
            using (var writer = new BinaryWriter(File.Create(half)))
            {
                writer.Write(new byte[HeaderSize]);
                foreach (var file in files)
                {
                    writer.Write(file.Content);
                }
                WriteIndex(writer, files);
            }
            File.Move(half, path, overwrite: true);
        }
        finally
        {
            File.Delete(half);
        }
    }

    private static void WriteIndex(BinaryWriter writer, IReadOnlyCollection<PackageFile> files)
    {
        const uint noSharedKeys = 4;
        var index = (uint)writer.BaseStream.Position;
        writer.Write(noSharedKeys);
        writer.Write(0u);
        var place = (uint)HeaderSize;
        foreach (var (key, content) in files)
        {
            writer.Write(key.TypeId);
            writer.Write(key.GroupId);
            writer.Write(key.InstanceId);
            writer.Write(place);
            writer.Write((uint)content.Length | IsPlain);
            writer.Write((uint)content.Length);
            writer.Write((ushort)0);
            writer.Write((ushort)1);
            place += (uint)content.Length;
        }
        var size = (uint)writer.BaseStream.Position - index;

        foreach (var (at, value) in new[] { (0, Magic), (4, 3u), (36, (uint)files.Count), (44, size), (60, 3u), (64, index) })
        {
            writer.BaseStream.Position = at;
            writer.Write(value);
        }
    }
}

internal readonly record struct PackageFile(ResourceKey Key, byte[] Content);
