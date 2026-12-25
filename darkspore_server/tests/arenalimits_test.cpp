// Include
#include <doctest/doctest.h>

#include "game/arenalimits.h"

using Game::ArenaLimits;

TEST_CASE("In a match a value ends at five times the limit of the class") {
	CHECK(ArenaLimits::Within(400.f, 100.f) == 400.f);
	CHECK(ArenaLimits::Within(700.f, 100.f) == 500.f);
	CHECK(ArenaLimits::Within(700.f, 0.f) == 700.f);
}

TEST_CASE("Heroes get 1,000 health more in a match, above their limit too") {
	CHECK(ArenaLimits::MaxHealth(320.f, 400.f, true) == 1'320.f);
	CHECK(ArenaLimits::MaxHealth(9'000.f, 400.f, true) == 3'000.f);
}

TEST_CASE("A summoned creature has at most 1,000 health in a match") {
	CHECK(ArenaLimits::MaxHealth(250.f, 0.f, false) == 250.f);
	CHECK(ArenaLimits::MaxHealth(4'000.f, 0.f, false) == 1'000.f);
	CHECK(ArenaLimits::MaxHealth(0.f, 0.f, false) == 0.f);
}
