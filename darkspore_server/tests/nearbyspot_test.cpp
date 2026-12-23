#include <doctest/doctest.h>

#include "game/nearbyspot.h"

#include <glm/gtc/constants.hpp>

using namespace Game;

static const glm::vec3 center(100, 50, 7);
static const glm::quat unturned(1, 0, 0, 0);

TEST_CASE("a spot in the square reaches the range to each side, at the object's height") {
	CHECK(NearbySpot::InSquare(center, unturned, 5, 0, 1) == glm::vec3(95, 55, 7));
	CHECK(NearbySpot::InSquare(center, unturned, 5, 0.5f, 0.5f) == center);
}

TEST_CASE("the square turns with the object") {
	const auto quarterTurn = glm::angleAxis(glm::half_pi<float>(), glm::vec3(0, 0, 1));
	const auto spot = NearbySpot::InSquare(center, quarterTurn, 5, 1, 0.5f);
	CHECK(spot.x == doctest::Approx(100));
	CHECK(spot.y == doctest::Approx(55));
}

TEST_CASE("a spot in the circle is never further than the range") {
	CHECK(glm::distance(NearbySpot::InCircle(center, 5, 0.3f, 1), center) == doctest::Approx(5));
	CHECK(NearbySpot::InCircle(center, 5, 0.3f, 0) == center);
}

TEST_CASE("a negative range is none") {
	CHECK(NearbySpot::InSquare(center, unturned, -3, 1, 1) == center);
}
