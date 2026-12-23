// Include
#include <doctest/doctest.h>

#include "game/gravityfield.h"

using Game::GravityField;

namespace {
	const GravityField orb { .radius = 8, .force = -200, .forceForMover = -2 };
	const GravityField::Body center { { 10, 0, 5 }, 1 };
}

TEST_CASE("A gravity field pulls hardest at its middle and not at all past its edge") {
	// Touching: the whole force, toward the orb.
	const auto touching = orb.PushOn(center, { { 12, 0, 0 }, 1 }, true);
	CHECK(touching.x == doctest::Approx(-2));
	CHECK(touching.y == doctest::Approx(0));
	CHECK(touching.z == doctest::Approx(0));

	CHECK(orb.PushOn(center, { { 16, 0, 0 }, 1 }, true).x == doctest::Approx(-1));
	CHECK(orb.PushOn(center, { { 16, 0, 0 }, 1 }, false).x == doctest::Approx(-100));
	CHECK(orb.PushOn(center, { { 21, 0, 0 }, 1 }, true).x == 0);
	CHECK(GravityField {}.PushOn(center, { { 11, 0, 0 }, 1 }, true).x == 0);
}

TEST_CASE("A walker goes faster toward the orb and slower away from it") {
	const glm::vec3 pull(-2, 0, 0);
	CHECK(GravityField::WalkingScale(pull, { -1, 0, 0 }) == doctest::Approx(1.8));
	CHECK(GravityField::WalkingScale(pull, { 1, 0, 0 }) == doctest::Approx(0.2));
	CHECK(GravityField::WalkingScale(pull, { 0, 1, 0 }) == doctest::Approx(0.6));
	CHECK(GravityField::WalkingScale({}, { 0, 1, 0 }) == 1);
}
