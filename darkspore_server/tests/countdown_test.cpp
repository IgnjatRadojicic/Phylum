// Include
#include <doctest/doctest.h>

#include "game/countdown.h"

using Game::Countdown;

TEST_CASE("A countdown warns twice and then ends") {
	Countdown countdown;
	countdown.Start(1'000);
	const auto end = 1'000 + Countdown::length;
	CHECK_FALSE(countdown.TakeWarning(end - 60'001));
	CHECK(countdown.TakeWarning(end - 60'000) == 60);
	CHECK_FALSE(countdown.TakeWarning(end - 59'000));
	CHECK(countdown.TakeWarning(end - 20'000) == 20);
	CHECK_FALSE(countdown.TakeWarning(end - 1));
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
	CHECK(countdown.TakeWarning(260'000) == 60); // Warns again
}
