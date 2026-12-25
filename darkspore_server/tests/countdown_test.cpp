// Include
#include <doctest/doctest.h>

#include "game/countdown.h"

using Game::Countdown;

TEST_CASE("A countdown warns again and again and then ends") {
	Countdown countdown;
	countdown.Start(1'000);
	const auto end = 1'000 + Countdown::length;
	CHECK_FALSE(countdown.TakeWarning(end - 90'001));
	CHECK(countdown.TakeWarning(end - 90'000) == 90);
	CHECK_FALSE(countdown.TakeWarning(end - 89'000));
	uint32_t warnings = 1, last = 90;
	for (auto now = end - 89'000; now < end; now += 100) {
		if (const auto seconds = countdown.TakeWarning(now)) {
			CHECK(last - *seconds <= 10);
			CHECK(now == end - *seconds * 1000ull);
			last = *seconds;
			++warnings;
		}
	}
	CHECK(warnings == 12);
	CHECK(last == 3);
	CHECK_FALSE(countdown.IsOver(end - 1));
	CHECK(countdown.IsOver(end));
}

TEST_CASE("A countdown that runs is not started again") {
	Countdown countdown;
	CHECK_FALSE(countdown.IsOver(1'000'000));
	CHECK_FALSE(countdown.TakeWarning(1'000'000));
	countdown.Start(0);
	countdown.Start(100'000);
	CHECK(countdown.IsOver(Countdown::length));
	countdown.Stop();
	CHECK_FALSE(countdown.IsOver(Countdown::length));
	countdown.Start(200'000);
	CHECK_FALSE(countdown.IsOver(200'000));
	CHECK(countdown.TakeWarning(230'000) == 90); // Warns again
}
