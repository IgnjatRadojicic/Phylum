// Include
#include <doctest/doctest.h>

#include "game/healing.h"

using Game::Healing;

TEST_CASE("A hero's heal grows with the main attribute, not with the level") {
	const Healing healing { .coefficient = 0.02f, .mainAttribute = 60.f, .ignoredPoints = 10.f, .levelMultiplier = 3.f, .isByHero = true };
	CHECK(healing.Scale() == doctest::Approx(2.f));
}

TEST_CASE("An enemy's heal grows with the level, and its coefficient does not count") {
	const Healing healing { .coefficient = 0.5f, .mainAttribute = 60.f, .levelMultiplier = 3.f };
	CHECK(healing.Scale() == doctest::Approx(3.f));
}

TEST_CASE("What increases healing counts for everybody") {
	CHECK(Healing { .increase = 0.5f }.Scale() == doctest::Approx(1.5f));
	CHECK(Healing { .increase = 0.5f, .isByHero = true }.Scale() == doctest::Approx(1.5f));
}
