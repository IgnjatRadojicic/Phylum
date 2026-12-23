
// Include
#include <doctest/doctest.h>

#include "game/playerlevels.h"

using Game::PlayerLevels;

TEST_CASE("A level ends with the last point of its experience, as in the client") {
	CHECK(PlayerLevels::Of(0) == 1);
	CHECK(PlayerLevels::Of(100) == 1);
	CHECK(PlayerLevels::Of(101) == 2);
	CHECK(PlayerLevels::Of(335) == 3);
	CHECK(PlayerLevels::Of(3000) == 3);
	CHECK(PlayerLevels::Of(3001) == 4);
}

TEST_CASE("Each level after the tutorial's brings a hero") {
	CHECK(PlayerLevels::HeroesFor(1) == 0);
	CHECK(PlayerLevels::HeroesFor(3) == 0);
	CHECK(PlayerLevels::HeroesFor(5) == 2);
}

TEST_CASE("The last level has no end") {
	CHECK(PlayerLevels::Of(PlayerLevels::MostExperience() - 1) == 99);
	CHECK(PlayerLevels::Of(PlayerLevels::MostExperience()) == PlayerLevels::highest);
	CHECK(PlayerLevels::Of(4000000000) == PlayerLevels::highest);
}
