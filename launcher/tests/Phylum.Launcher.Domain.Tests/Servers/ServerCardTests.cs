using Phylum.Launcher.Domain.Servers;

namespace Phylum.Launcher.Domain.Tests.Servers;

public class ServerCardTests
{
    [Theory]
    [InlineData("  Zelem's Nexus ", "Zelem's Nexus")]
    [InlineData("Čuvari [EU] #1", "Čuvari [EU] #1")]
    public void Takes_a_plain_name(string text, string expected)
    {
        Assert.True(ServerName.TryCreate(text, out var name));
        Assert.Equal(expected, name.Value);
    }

    [Theory]
    [InlineData(null)]
    [InlineData("   ")]
    [InlineData("two\nlines")]
    [InlineData("turned \u202E around")]
    [InlineData("in\u200Bvisible")]
    [InlineData("x\u0336\u0336\u0336")] // Marks that cover what is beside them
    [InlineData("\uD83D\uDE00")] // An emoji
    [InlineData("a name of more than thirty-two letters")]
    public void Refuses_a_name_that_deceives_or_is_too_long(string? text) => Assert.False(ServerName.TryCreate(text, out _));

    [Theory]
    [InlineData(null, "")]
    [InlineData(" one line ", "one line")]
    [InlineData("first \r\nsecond", "first\nsecond")]
    public void Takes_a_description_of_up_to_two_lines(string? text, string expected)
    {
        Assert.True(ServerDescription.TryCreate(text, out var description));
        Assert.Equal(expected, description.Value);
    }

    [Theory]
    [InlineData("1\n2\n3")]
    [InlineData("fine\nturned \u202E around")]
    public void Refuses_other_descriptions(string text) => Assert.False(ServerDescription.TryCreate(text, out _));

    [Fact]
    public void Refuses_a_description_that_is_too_long()
    {
        Assert.True(ServerDescription.TryCreate(new string('x', 120), out _));
        Assert.False(ServerDescription.TryCreate(new string('x', 121), out _));
        Assert.False(ServerDescription.TryCreate(new string('x', 60) + "\n" + new string('x', 60), out _));
    }

    [Fact]
    public void Takes_only_a_small_png_of_64_by_64_as_icon()
    {
        Assert.True(ServerIcon.TryCreate(Png(64, 64), out _));
        Assert.False(ServerIcon.TryCreate(Png(64, 65), out _));
        Assert.False(ServerIcon.TryCreate(Png(60_000, 60_000), out _));
        Assert.False(ServerIcon.TryCreate(Png(64, 64, size: 20 * 1024 + 1), out _));
        Assert.False(ServerIcon.TryCreate(Png(64, 64).AsSpan(0, 20), out _));
        Assert.False(ServerIcon.TryCreate(new byte[100], out _));
    }

    private static byte[] Png(int width, int height, int size = 100)
    {
        var png = new byte[size];
        byte[] start = [0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0, 0, 0, 13, 0x49, 0x48, 0x44, 0x52, 0, 0, (byte)(width >> 8), (byte)width, 0, 0, (byte)(height >> 8), (byte)height];
        start.CopyTo(png, 0);
        return png;
    }
}
