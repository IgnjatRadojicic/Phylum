
#include <doctest/doctest.h>

#include "game/spheresweep.h"

using Game::SphereSweep;

namespace {
	// A wall across the way at x = 5, as one triangle.
	const glm::vec3 a(5, -10, 0);
	const glm::vec3 b(5, 10, 0);
	const glm::vec3 c(5, 0, 10);

	std::optional<SphereSweep::Contact> Shoot(const glm::vec3& from, const glm::vec3& to, float radius) {
		return SphereSweep(from, to, radius).Touch(a, b, c);
	}
}

TEST_CASE("a ball stops at a wall when its surface touches it") {
	const auto contact = Shoot({ 0, 0, 2 }, { 10, 0, 2 }, 0.5f);
	REQUIRE(contact.has_value());
	CHECK(contact->progress == doctest::Approx(0.45f));
	CHECK(contact->point.x == doctest::Approx(5));
	CHECK(contact->point.z == doctest::Approx(2));
}

TEST_CASE("both sides of a wall stop a ball") {
	CHECK(Shoot({ 10, 0, 2 }, { 0, 0, 2 }, 0.5f).has_value());
}

TEST_CASE("a ball that ends before the wall, leaves it or flies along it does not touch it") {
	CHECK_FALSE(Shoot({ 0, 0, 2 }, { 4, 0, 2 }, 0.5f).has_value());
	CHECK_FALSE(Shoot({ 4, 0, 2 }, { 0, 0, 2 }, 0.5f).has_value());
	CHECK_FALSE(Shoot({ 4, -5, 2 }, { 4, 5, 2 }, 0.5f).has_value());
}

TEST_CASE("a ball that passes just over the edge still brushes it") {
	const auto contact = Shoot({ 0, 0, -0.3f }, { 10, 0, -0.3f }, 0.5f);
	REQUIRE(contact.has_value());
	CHECK(contact->progress == doctest::Approx(0.46f));
	CHECK(contact->point.z == doctest::Approx(0));
	CHECK_FALSE(Shoot({ 0, 0, -0.6f }, { 10, 0, -0.6f }, 0.5f).has_value());
}

TEST_CASE("a ball brushes a corner") {
	const auto contact = Shoot({ 0, 0, 10.3f }, { 10, 0, 10.3f }, 0.5f);
	REQUIRE(contact.has_value());
	CHECK(contact->progress == doctest::Approx(0.46f));
	CHECK(contact->point.z == doctest::Approx(10));
}

TEST_CASE("a line without width meets only the face") {
	CHECK(Shoot({ 0, 0, 2 }, { 10, 0, 2 }, 0)->progress == doctest::Approx(0.5f));
	CHECK_FALSE(Shoot({ 0, 0, -0.1f }, { 10, 0, -0.1f }, 0).has_value());
}

TEST_CASE("a ball that touches the wall already has gone nowhere") {
	const auto contact = Shoot({ 4.8f, 0, 2 }, { 0, 0, 2 }, 0.5f);
	REQUIRE(contact.has_value());
	CHECK(contact->progress == 0);
}

TEST_CASE("a ball that stands still touches only what is there") {
	CHECK_FALSE(Shoot({ 0, 0, 2 }, { 0, 0, 2 }, 0.5f).has_value());
	CHECK(Shoot({ 5, 0, 2 }, { 5, 0, 2 }, 0.5f).has_value());
}
