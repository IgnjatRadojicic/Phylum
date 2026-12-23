
// Include
#include <doctest/doctest.h>

#include "game/bodysphere.h"

using namespace Game;

TEST_CASE("a size class reaches from the feet to its top corner") {
	// A tempest or ravager: 1.5 wide and 3.75 high.
	CHECK(BodySphere::RadiusOfSize({ 1.5f, 1.5f, 3.75f }) == doctest::Approx(3.897f).epsilon(0.001));
	// A large boss.
	CHECK(BodySphere::RadiusOfSize({ 4.5f, 4.5f, 9.f }) == doctest::Approx(9.546f).epsilon(0.001));
}

TEST_CASE("a box of its own reaches to its furthest corner") {
	CHECK(BodySphere::RadiusOfBox({ -1.f, -2.f, 0.f }, { 3.f, 1.f, 6.f }) == doctest::Approx(7.f));
	CHECK(BodySphere::RadiusOfBox({ 0.f, 0.f, 0.f }, { 0.f, 0.f, 0.f }) == 0.f);
}

TEST_CASE("the flamethrower's four metres reach a hero at the edge of its range") {
	// Range is counted from edge to edge, the flame from the attacker's middle.
	const float bodies = 1.06f + 1.41f;
	const float furthestCast = 4.f + bodies;
	CHECK(furthestCast < 4.f + BodySphere::RadiusOfSize({ 2.f, 2.f, 4.f }));
}
