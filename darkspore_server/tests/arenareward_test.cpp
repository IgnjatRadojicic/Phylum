
// Include
#include <doctest/doctest.h>

#include "game/arenareward.h"

namespace {
	constexpr uint64_t minute = 60 * 1000;
}

TEST_CASE("A PvP match pays by the player's level") {
	CHECK(Game::ArenaReward::DNA(20, true, 2, 5 * minute) == 100);
	CHECK(Game::ArenaReward::DNA(20, false, 2, 5 * minute) == 50);
	CHECK(Game::ArenaReward::DNA(20, true, 4, 5 * minute) == 300);
	CHECK(Game::ArenaReward::DNA(20, false, 4, 5 * minute) == 100);
}

TEST_CASE("A quick match pays half, but never nothing") {
	CHECK(Game::ArenaReward::DNA(20, true, 2, 2 * minute) == 50);
	CHECK(Game::ArenaReward::DNA(1, false, 2, minute) == 1);
}
