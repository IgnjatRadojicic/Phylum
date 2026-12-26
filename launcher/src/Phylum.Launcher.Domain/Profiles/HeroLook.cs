using System.Buffers.Binary;
using System.Diagnostics.CodeAnalysis;
using System.Security.Cryptography;
using Phylum.Launcher.Domain.Files;

namespace Phylum.Launcher.Domain.Profiles;

/// <summary>
/// How a hero looks that the player has changed in the editor: two pictures, of which the large one also holds the hero
/// itself, as in Spore. The save only names them, and the game does not get past the login if they are missing.
/// </summary>
public sealed class HeroLook
{
    public const int LargeSide = 256, ThumbSide = 128;

    /// <summary>More than the pixels need without any packing.</summary>
    public const int MaxBytes = 300 * 1024;

    private HeroLook(uint hero, byte[] large, byte[] thumb) => (Hero, Large, Thumb, Number) = (hero, large, thumb, NumberOf(large));

    /// <summary>The hero's number in its save. Every player's first hero has the same.</summary>
    public uint Hero { get; }

    /// <summary>
    /// Made from the picture, for the hero's "version" in the save. So the same look has the same number on every computer,
    /// and those of two players do not get mixed up, though the server and the game know a look by these two numbers only.
    /// </summary>
    public uint Number { get; }

    public HeroLookId Id => new(Hero, Number);

    public ReadOnlyMemory<byte> Large { get; }

    public ReadOnlyMemory<byte> Thumb { get; }

    /// <summary>The pictures may come from a stranger. False if they are not two whole ones of the right size.</summary>
    public static bool TryCreate(uint hero, byte[]? large, byte[]? thumb, [NotNullWhen(true)] out HeroLook? look)
    {
        look = IsPicture(large, LargeSide) && IsPicture(thumb, ThumbSide) ? new HeroLook(hero, large!, thumb!) : null;
        return look is not null;
    }

    private static bool IsPicture(byte[]? file, int side) => file is { Length: <= MaxBytes } && Png.IsSquare(file, side) && Png.IsWhole(file);

    /// <summary>30 bits, and never 0 or 1: 1 is a hero that was never changed. The server does the same (HeroPictures::VersionOf).</summary>
    public static uint NumberOf(ReadOnlySpan<byte> large) => Math.Max(BinaryPrimitives.ReadUInt32BigEndian(SHA256.HashData(large)) >> 2, 2);
}
