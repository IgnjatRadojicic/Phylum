
// Include
#include "game/fallingshot.h"

#include <doctest/doctest.h>

using Game::FallingShot;

TEST_CASE("a shot from above lands on the ground, not at the end of its range") {
	const auto landing = FallingShot({ 5, 6, 20 }, { 0, 0, -1 }, 18).LandingAt(10);
	REQUIRE(landing.has_value());
	CHECK(landing->x == doctest::Approx(5));
	CHECK(landing->y == doctest::Approx(6));
	CHECK(landing->z == doctest::Approx(10));
}

TEST_CASE("the direction does not have to be one unit long") {
	const auto landing = FallingShot({ 0, 0, 20 }, { 1, 0, -10 }, 18).LandingAt(10);
	REQUIRE(landing.has_value());
	CHECK(landing->x == doctest::Approx(1));
	CHECK(landing->z == doctest::Approx(10));
}

TEST_CASE("a shot that flies across the level does not land") {
	CHECK_FALSE(FallingShot({ 0, 0, 2 }, { 1, 0, 0 }, 30).LandingAt(0).has_value());
	CHECK_FALSE(FallingShot({ 0, 0, 2 }, { 1, 0, -0.2f }, 30).LandingAt(0).has_value());
}

TEST_CASE("a shot does not land on ground above it or out of its range") {
	CHECK_FALSE(FallingShot({ 0, 0, 5 }, { 0, 0, -1 }, 18).LandingAt(10).has_value());
	CHECK_FALSE(FallingShot({ 0, 0, 40 }, { 0, 0, -1 }, 18).LandingAt(10).has_value());
	CHECK_FALSE(FallingShot({ 0, 0, 40 }, { 0, 0, 0 }, 18).LandingAt(10).has_value());
}
