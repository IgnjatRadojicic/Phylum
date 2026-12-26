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

        Assert.Equal(one.Number, same.Number);
        Assert.NotEqual(one.Number, other.Number);
    }

    /// <summary>The numbers are in saves, and the server makes them too, so this must never change. The same values are in its tests.</summary>
    [Fact]
    public void The_number_is_the_one_that_the_server_makes() =>
        Assert.Equal(1007329475u, HeroLook.NumberOf([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, .. "rest"u8]));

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
