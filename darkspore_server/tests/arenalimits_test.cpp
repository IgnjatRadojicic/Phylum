// Include
#include <doctest/doctest.h>

#include "game/arenalimits.h"

using Game::ArenaLimits;

TEST_CASE("In a match the bought upgrades raise a class's limits at most five times") {
	CHECK(ArenaLimits::LimitScale(1.f) == 1.f);
	CHECK(ArenaLimits::LimitScale(3.5f) == 3.5f);
	CHECK(ArenaLimits::LimitScale(5.f) == 5.f);
	CHECK(ArenaLimits::LimitScale(250.f) == 5.f);
}
