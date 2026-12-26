using System.Diagnostics.CodeAnalysis;
using Phylum.Launcher.Domain.Files;

namespace Phylum.Launcher.Domain.Servers;

/// <summary>A PNG of 64 x 64. Its size is read from the first bytes, so that a stranger's picture is refused before it is unpacked.</summary>
public sealed class ServerIcon
{
    public const int Side = 64;

    /// <summary>A little more than 64 x 64 pixels need without any packing.</summary>
    public const int MaxBytes = 20 * 1024;

    private ServerIcon(ReadOnlyMemory<byte> png) => Content = png;

    public ReadOnlyMemory<byte> Content { get; }

    public static bool TryCreate(ReadOnlySpan<byte> png, [NotNullWhen(true)] out ServerIcon? icon)
    {
        var isIcon = png.Length <= MaxBytes && Png.IsSquare(png, Side);
        icon = isIcon ? new ServerIcon(png.ToArray()) : null;
        return isIcon;
    }
}
