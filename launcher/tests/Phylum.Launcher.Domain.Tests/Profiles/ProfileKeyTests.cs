using Phylum.Launcher.Domain.Profiles;

namespace Phylum.Launcher.Domain.Tests.Profiles;

public class ProfileKeyTests
{
    [Fact]
    public void Survives_being_stored()
    {
        var key = ProfileKey.New();
        Assert.True(key.Matches(ProfileKey.From(key.ToArray())));
        Assert.False(key.Matches(ProfileKey.New()));
    }

    [Fact]
    public void Never_prints_itself() => Assert.Equal("(secret)", ProfileKey.New().ToString());

    [Fact]
    public void Refuses_another_length() => Assert.Throws<ArgumentException>(() => ProfileKey.From([1, 2, 3]));

    [Theory]
    [InlineData("someone@example.com", true)]
    [InlineData("../../etc/passwd", false)]
    [InlineData("a\\b", false)]
    [InlineData("..", false)]
    [InlineData("", false)]
    public void A_save_never_leads_out_of_its_folder(string text, bool isValid) =>
        Assert.Equal(isValid, SaveKey.TryCreate(text, out _));
}
