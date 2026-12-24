using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Domain.Tests.Profiles;

public class ProfileNameTests
{
    [Theory]
    [InlineData("Mirelle", "Mirelle")]
    [InlineData("  Storm Striker ", "Storm Striker")]
    [InlineData("x_-9", "x_-9")]
    public void Takes_plain_names_without_the_spaces_around_them(string text, string expected)
    {
        Assert.True(ProfileName.TryCreate(text, out var name));
        Assert.Equal(expected, name.Value);
    }

    [Theory]
    [InlineData(null)]
    [InlineData("   ")]
    [InlineData("two  spaces")]
    [InlineData("../up")]
    [InlineData("<name>")]
    [InlineData("line\nbreak")]
    [InlineData("a name of more than twenty letters")]
    public void Refuses_everything_else(string? text) => Assert.False(ProfileName.TryCreate(text, out _));

    [Fact]
    public void Ignores_case_when_comparing() => Assert.Equal(Name("mirelle"), Name("Mirelle"));

    [Fact]
    public void Stays_short_enough_with_a_number()
    {
        Assert.Equal("Mirelle 2", Name("Mirelle").WithNumber(2).Value);
        Assert.Equal("abcdefghijklmnopq 12", Name("abcdefghijklmnopqrst").WithNumber(12).Value);
    }

    private static ProfileName Name(string text) => ProfileName.TryCreate(text, out var name) ? name : throw new ArgumentException(text);
}
