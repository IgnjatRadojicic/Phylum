using System.Buffers.Binary;

namespace Phylum.Launcher.Domain.Files;

/// <summary>Looks at a PNG without unpacking it, so that a stranger's file can be refused before that.</summary>
internal static class Png
{
    // Every PNG begins with its signature and a header of 13 bytes, which starts with width and height
    private static ReadOnlySpan<byte> Start => [0x89, (byte)'P', (byte)'N', (byte)'G', 0x0d, 0x0a, 0x1a, 0x0a, 0, 0, 0, 13, (byte)'I', (byte)'H', (byte)'D', (byte)'R'];

    public static bool IsSquare(ReadOnlySpan<byte> file, int side) => file.Length >= Start.Length + 8
        && file.StartsWith(Start)
        && BinaryPrimitives.ReadUInt32BigEndian(file[Start.Length..]) == side
        && BinaryPrimitives.ReadUInt32BigEndian(file[(Start.Length + 4)..]) == side;

    /// <summary>Whether it is there to its last part, and nothing comes after that.</summary>
    public static bool IsWhole(ReadOnlySpan<byte> file) =>
        file.EndsWith((ReadOnlySpan<byte>)[0, 0, 0, 0, (byte)'I', (byte)'E', (byte)'N', (byte)'D', 0xae, 0x42, 0x60, 0x82]);
}
