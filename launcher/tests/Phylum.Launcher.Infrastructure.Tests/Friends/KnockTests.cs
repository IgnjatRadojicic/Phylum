using System.Net;
using Phylum.Launcher.Infrastructure.Friends;
using Phylum.Launcher.Quic;

namespace Phylum.Launcher.Infrastructure.Tests.Friends;

public sealed class KnockTests
{
    private readonly KnockLimit _limit = new();

    private static IPAddress Stranger(int number) => new([198, 51, (byte)(number / 250), (byte)(number % 250)]);

    [Fact]
    public void A_crowd_of_strangers_does_not_keep_a_known_player_out()
    {
        var player = IPAddress.Parse("203.0.113.7");
        var inside = Enumerable.Range(0, 500).Count(i => _limit.TryBegin(Stranger(i), isKnown: false));

        Assert.Equal(KnockLimit.Most - KnockLimit.KeptForKnown, inside);
        Assert.False(_limit.TryBegin(player, isKnown: false));  // The same player on the first visit
        Assert.True(_limit.TryBegin(player, isKnown: true));

        _limit.End(Stranger(0));
        _limit.End(player);
        Assert.True(_limit.TryBegin(Stranger(1000), isKnown: false));
    }

    [Fact]
    public void Nobody_gets_more_than_a_few_places_from_one_address()
    {
        var player = IPAddress.Parse("203.0.113.7");
        Assert.Equal(KnockLimit.MostFromOnePlace, Enumerable.Range(0, 20).Count(_ => _limit.TryBegin(player, isKnown: true)));
        _limit.End(player);
        Assert.True(_limit.TryBegin(player, isKnown: true));
    }

    [Fact]
    public void Known_players_together_still_have_a_limit() =>
        Assert.Equal(KnockLimit.Most, Enumerable.Range(0, 500).Count(i => _limit.TryBegin(Stranger(i), isKnown: true)));

    [Fact]
    public void An_address_is_known_for_two_weeks_and_the_oldest_make_room()
    {
        var clock = new HandClock();
        var lately = new LatelyIn(clock);
        lately.Add(Stranger(0));
        Assert.True(lately.Contains(Stranger(0)));
        Assert.False(lately.Contains(Stranger(1)));
        clock.Now += LatelyIn.Lately;
        Assert.False(lately.Contains(Stranger(0)));

        for (var i = 1; i <= LatelyIn.Most + 1; ++i)
        {
            clock.Now += TimeSpan.FromMilliseconds(1);
            lately.Add(Stranger(i));
        }
        Assert.False(lately.Contains(Stranger(1)));
        Assert.True(lately.Contains(Stranger(LatelyIn.Most + 1)));
    }

    private sealed class HandClock : TimeProvider
    {
        public DateTimeOffset Now { get; set; } = new(2026, 12, 28, 12, 0, 0, TimeSpan.Zero);

        public override DateTimeOffset GetUtcNow() => Now;
    }
}
