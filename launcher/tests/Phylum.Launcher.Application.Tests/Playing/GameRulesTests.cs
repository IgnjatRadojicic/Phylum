using System.Text;
using Phylum.Launcher.Application.Playing;

namespace Phylum.Launcher.Application.Tests.Playing;

public sealed class GameRulesTests
{
    [Fact]
    public void What_is_usual_is_not_kept_and_the_rest_is_written_in_one_way()
    {
        var clean = GameRules.Clean(new Dictionary<string, string> { ["dna"] = "2.0", ["Pvp"] = "True", ["Experience"] = "1.00", ["Revivals"] = "5", ["Nothing"] = "1", ["Elites"] = "1,5" });

        Assert.Equal(new Dictionary<string, string> { ["Dna"] = "2", ["Revivals"] = "5" }, clean);
        Assert.Equal((2, 1, true), (GameRules.NumberOf(clean, "Dna"), GameRules.NumberOf(clean, "Experience"), GameRules.IsOn(clean, "Pvp")));
    }

    [Fact]
    public void A_text_is_as_long_as_the_game_server_counts_it()
    {
        Assert.Empty(GameRules.Problems(new Dictionary<string, string> { ["Welcome"] = new('ж', 100) }, "Rules"));
        Assert.NotEmpty(GameRules.Problems(new Dictionary<string, string> { ["Welcome"] = new('ж', 101) }, "Rules"));
    }

    [Fact]
    public void A_fleet_can_want_what_is_usual_where_the_server_does_not()
    {
        var own = GameRules.Clean(new Dictionary<string, string> { ["Dna"] = "1", ["Orbs"] = "3" }, keepUsual: true);

        Assert.Equal(new Dictionary<string, string> { ["Elites"] = "2", ["Orbs"] = "3" }, GameRules.Join(new Dictionary<string, string> { ["Dna"] = "5", ["Elites"] = "2" }, own));
    }

    [Fact]
    public void An_announcement_is_one_line_that_the_server_takes()
    {
        Assert.Equal("Back in 5 minutes", Announcement.Clean("  Back\n in\t5  minutes\r\nstop\n".Replace("stop", "", StringComparison.Ordinal)));
        Assert.Equal("a stop", Announcement.Clean("a\nstop"));  // Never an order of its own
        Assert.Equal("", Announcement.Clean(" \n\u0007 "));
        var longest = Announcement.Clean(new string('ö', 300));
        Assert.Equal(Announcement.Longest, Encoding.UTF8.GetByteCount(longest));
    }
}
