#include <doctest/doctest.h>

#include "game/navigation.h"

using namespace Game;

// Two islands on one line: 0 to 20 at height 0, and 30 to 40 at height 10.
static Navigation Islands() {
	const auto square = [](float left, float z, uint32_t west, uint32_t east) -> NavLayer::Polygon {
		return {
			{ { left, 0, z }, NavLayer::none }, { { left + 10, 0, z }, east },
			{ { left + 10, 10, z }, NavLayer::none }, { { left, 10, z }, west }
		};
	};
	std::vector<NavLayer> layers;
	layers.emplace_back(std::vector { square(0, 0, NavLayer::none, 1), square(10, 0, 0, NavLayer::none), square(30, 10, NavLayer::none, NavLayer::none) }, 1.f);
	return Navigation(NavMesh(std::move(layers)));
}

static const Navigation::Walker walker { { 5, 5, 0 }, 1 };

TEST_CASE("only ground the walker can get to is reachable") {
	const auto navigation = Islands();
	CHECK(navigation.IsReachable(walker, { 15, 5, 3 }));
	CHECK_FALSE(navigation.IsReachable(walker, { 15, 5, 6 }));
	CHECK_FALSE(navigation.IsReachableExact(walker, { 15, 5, 3 }));
	CHECK(navigation.IsReachableExact(walker, { 15, 5, 0.5f }));
	CHECK_FALSE(navigation.IsReachable(walker, { 25, 5, 0 }));
	CHECK_FALSE(navigation.IsReachable(walker, { 35, 5, 10 }));
}

TEST_CASE("the closest ground may be out of reach, the closest reachable is not") {
	const auto navigation = Islands();
	CHECK(navigation.Closest({ 35, 5, 9 }) == glm::vec3(35, 5, 10));
	CHECK(navigation.ClosestReachable(walker, { 35, 5, 9 }) == glm::vec3(20, 5, 0));
}

TEST_CASE("a slide and a roll end where the ground does") {
	const auto navigation = Islands();
	CHECK(navigation.Slide(walker, { 35, 5, 0 }).x == doctest::Approx(20));
	CHECK(navigation.Roll(walker, { 35, 5, 0 }).x == doctest::Approx(20));
	CHECK(navigation.Roll(walker, { 12, 5, 0 }).x == doctest::Approx(12));
}

TEST_CASE("without a map every point is good ground") {
	const Navigation navigation;
	const glm::vec3 point(50, 60, 7);
	CHECK(navigation.Closest(point) == point);
	CHECK(navigation.IsReachable(walker, point));
	CHECK(navigation.Slide(walker, point) == point);
	CHECK(navigation.Route(walker, point) == std::vector { point });
}
