#include <doctest/doctest.h>

#include "game/orbit.h"

#include <glm/gtc/constants.hpp>

using Game::Orbit;

namespace {
	const glm::vec3 up(0, 0, 1);
	const glm::vec3 forward(0, 1, 0);
}

TEST_CASE("an orbit goes round at its speed along the circle") {
	const Orbit orbit(2, 40, 10);
	const float quarter = glm::half_pi<float>() * 40 / 10;
	const auto direction = orbit.Turn({ 1, 0, 0 }, up, quarter);
	CHECK(direction.x == doctest::Approx(0).epsilon(0.001));
	CHECK(direction.y == doctest::Approx(1));

	const auto position = orbit.GetPosition({ 100, 50, 10 }, direction);
	CHECK(position.x == doctest::Approx(100));
	CHECK(position.y == doctest::Approx(90));
	CHECK(position.z == doctest::Approx(12));
}

TEST_CASE("an orbit starts on the side where the object is") {
	const auto direction = Orbit::GetDirection({ 5, 5, 0 }, { 4, 5, 0 }, forward);
	CHECK(direction.x == doctest::Approx(-1));
	CHECK(direction.y == doctest::Approx(0));
}

TEST_CASE("an object on top of its owner starts in front of it") {
	CHECK(Orbit::GetDirection({ 5, 5, 0 }, { 5, 5, 0 }, forward) == forward);
}

TEST_CASE("an orbit without a radius takes 1") {
	const Orbit orbit(0, 0, 1);
	CHECK(orbit.GetPosition({}, { 1, 0, 0 }).x == doctest::Approx(1));
}
