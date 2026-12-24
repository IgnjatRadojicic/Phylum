using Phylum.Launcher.Domain.Campaign;

namespace Phylum.Launcher.Domain.Tests.Campaign;

public class CampaignProgressTests
{
    [Theory]
    [InlineData(0, "1-1")]
    [InlineData(3, "1-4")]
    [InlineData(4, "2-1")]
    [InlineData(71, "18-4")]
    [InlineData(72, null)]
    public void Names_the_next_level(int done, string? expected) => Assert.Equal(expected, new CampaignProgress(true, done).NextLevel);
}
