using System.Buffers.Binary;
using System.Diagnostics.CodeAnalysis;

namespace Phylum.Launcher.Domain.Servers;

/// <summary>A PNG of 64 x 64. Its size is read from the first bytes, so that a stranger's picture is refused before it is unpacked.</summary>
public sealed class ServerIcon
{
    public const int Side = 64;

    /// <summary>A little more than 64 x 64 pixels need without any packing.</summary>
    public const int MaxBytes = 20 * 1024;

    // Every PNG begins with its signature and a header of 13 bytes, which starts with width and height
    private static ReadOnlySpan<byte> Start => [0x89, (byte)'P', (byte)'N', (byte)'G', 0x0d, 0x0a, 0x1a, 0x0a, 0, 0, 0, 13, (byte)'I', (byte)'H', (byte)'D', (byte)'R'];

    private ServerIcon(ReadOnlyMemory<byte> png) => Png = png;

    public ReadOnlyMemory<byte> Png { get; }

    public static bool TryCreate(ReadOnlySpan<byte> png, [NotNullWhen(true)] out ServerIcon? icon)
    {
        var isIcon = png.Length <= MaxBytes
            && png.Length >= Start.Length + 8
            && png.StartsWith(Start)
            && BinaryPrimitives.ReadUInt32BigEndian(png[Start.Length..]) == Side
            && BinaryPrimitives.ReadUInt32BigEndian(png[(Start.Length + 4)..]) == Side;
        icon = isIcon ? new ServerIcon(png.ToArray()) : null;
        return isIcon;
    }
}
