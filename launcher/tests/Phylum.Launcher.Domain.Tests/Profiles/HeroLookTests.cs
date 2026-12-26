using System.Security.Cryptography;
using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Domain.Tests.Profiles;

public class HeroLookTests
{
    [Fact]
    public void The_same_look_has_the_same_number_everywhere()
    {
        Assert.True(HeroLook.TryCreate(4, Png(256, 1), Png(128, 1), out var one));
        Assert.True(HeroLook.TryCreate(4, Png(256, 1), Png(128, 2), out var same));
        Assert.True(HeroLook.TryCreate(4, Png(256, 3), Png(128, 1), out var other));

        // Written into saves, so it must never change: the first 30 bits of the large picture's SHA-256
        var hash = SHA256.HashData(Png(256, 1));
        Assert.Equal((uint)((hash[0] << 22) | (hash[1] << 14) | (hash[2] << 6) | (hash[3] >> 2)), one.Number);
        Assert.Equal(one.Number, same.Number);
        Assert.NotEqual(one.Number, other.Number);
    }

    [Fact]
    public void Takes_only_two_whole_pictures_of_the_right_size()
    {
        var (large, thumb) = (Png(256, 1), Png(128, 1));
        Assert.False(HeroLook.TryCreate(4, null, thumb, out _));
        Assert.False(HeroLook.TryCreate(4, thumb, large, out _));
        Assert.False(HeroLook.TryCreate(4, large[..^1], thumb, out _));
        Assert.False(HeroLook.TryCreate(4, [.. large, 0], thumb, out _));
        Assert.False(HeroLook.TryCreate(4, [.. large[..24], .. new byte[300 * 1024], .. large[24..]], thumb, out _));
    }

    /// <summary>Begins and ends as one of that size does.</summary>
    private static byte[] Png(int side, byte content) =>
    [
        0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0, 0, 0, 13, 0x49, 0x48, 0x44, 0x52, 0, 0, (byte)(side >> 8), (byte)side, 0, 0, (byte)(side >> 8), (byte)side,
        content, 0, 0, 0, 0, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82,
    ];
}
