#include <doctest/doctest.h>

#include "game/navigation.h"

#include <algorithm>
#include <cmath>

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

// One open field, 0 to 40 both ways, with a crate of 4 by 4 in the middle at 20, 20.
static Navigation Field() {
	std::vector<NavLayer> layers;
	layers.emplace_back(std::vector<NavLayer::Polygon> { {
		{ { 0, 0, 0 }, NavLayer::none }, { { 40, 0, 0 }, NavLayer::none }, { { 40, 40, 0 }, NavLayer::none }, { { 0, 40, 0 }, NavLayer::none }
	} }, 1.f);
	Navigation navigation(NavMesh(std::move(layers)));
	navigation.SetObstacle(7, { { 20, 20, 0 }, { -2, -2, 0 }, { 2, 2, 5 }, 0 });
	return navigation;
}

static const Navigation::Walker west { { 5, 20, 0 }, 1 };

TEST_CASE("a walk goes round an obstacle, its own radius away") {
	auto navigation = Field();
	const auto route = navigation.Route(west, { 35, 20, 0 });
	REQUIRE(route.size() == 3);
	CHECK(std::abs(route[0].y - 20) == doctest::Approx(3.05f));
	CHECK(route[0].x == doctest::Approx(16.95f));
	CHECK(route[1].x == doctest::Approx(23.05f));
	CHECK(route[2] == glm::vec3(35, 20, 0));

	// Broken, it is no longer in the way.
	navigation.RemoveObstacle(7);
	CHECK(navigation.Route(west, { 35, 20, 0 }).size() == 1);
}

TEST_CASE("a second obstacle beside the first is gone round too") {
	auto navigation = Field();
	navigation.SetObstacle(8, { { 20, 25, 0 }, { -2, -3, 0 }, { 2, 3, 5 }, 0 });
	navigation.SetObstacle(9, { { 20, 10, 0 }, { -2, -8, 0 }, { 2, 8, 5 }, 0 });
	const auto route = navigation.Route(west, { 35, 20, 0 });
	CHECK(route.back() == glm::vec3(35, 20, 0));
	float highest = 0;
	for (const auto& corner : route) { highest = std::max(highest, corner.y); }
	CHECK(highest == doctest::Approx(29.05f));
}

TEST_CASE("a closed door across the whole way stops the walk in front of it") {
	auto navigation = Field();
	// Turned a quarter, so its long side lies across.
	navigation.SetObstacle(8, { { 30, 20, 0 }, { -25, -1, 0 }, { 25, 1, 5 }, glm::radians(90.f) });
	const auto route = navigation.Route({ { 25, 5, 0 }, 1 }, { 35, 5, 0 });
	CHECK(route.back().x == doctest::Approx(28.f).epsilon(0.01));
	CHECK_FALSE(navigation.IsReachable(west, { 35, 5, 0 }));
	CHECK(navigation.IsReachable(west, { 25, 5, 0 }));
	navigation.RemoveObstacle(8);
	CHECK(navigation.IsReachable(west, { 35, 5, 0 }));
}

TEST_CASE("a knockback stops at an obstacle, and nothing stands inside one") {
	const auto navigation = Field();
	CHECK(navigation.Slide(west, { 35, 20, 0 }).x == doctest::Approx(17.f).epsilon(0.01));
	CHECK_FALSE(navigation.IsReachable(west, { 20, 20, 0 }));
	CHECK(glm::distance(navigation.ClosestReachable(west, { 21, 20, 0 }), glm::vec3(23.05f, 20, 0)) < 0.01f);
}

TEST_CASE("nobody is sent into a tree at the edge of the ground") {
	auto navigation = Field();
	// Half on the ground, half beyond its east edge at 40.
	navigation.SetObstacle(8, { { 40, 20, 0 }, { -2, -2, 0 }, { 2, 2, 5 }, 0 });
	const auto isFree = [](const glm::vec3& place) { return place.x < 37.01f || std::abs(place.y - 20) > 2.99f; };
	for (const auto& behind : { glm::vec3(41.5f, 20, 0), glm::vec3(44, 20.5f, 0), glm::vec3(39, 19, 0) }) {
		CHECK(isFree(navigation.Closest(behind)));
		CHECK(isFree(navigation.ClosestReachable(west, behind)));
		CHECK(isFree(navigation.Route(west, behind).back()));
	}
}

TEST_CASE("a way does not end inside an obstacle, however far in") {
	const auto navigation = Field();
	CHECK(navigation.Slide(west, { 18.5f, 20, 0 }).x == doctest::Approx(17.f).epsilon(0.01));
	CHECK(navigation.Slide(west, { 20, 20, 0 }).x == doctest::Approx(17.f).epsilon(0.01));
}

TEST_CASE("a shut gate holds where the way bends inside it") {
	// Three rooms in an L: from 0, 0 east to 20, then north to 20, 20. The way bends round 10, 10.
	std::vector<NavLayer> layers;
	layers.emplace_back(std::vector<NavLayer::Polygon> {
		{ { { 0, 0, 0 }, NavLayer::none }, { { 10, 0, 0 }, 1 }, { { 10, 10, 0 }, NavLayer::none }, { { 0, 10, 0 }, NavLayer::none } },
		{ { { 10, 0, 0 }, NavLayer::none }, { { 20, 0, 0 }, NavLayer::none }, { { 20, 10, 0 }, 2 }, { { 10, 10, 0 }, 0 } },
		{ { { 10, 10, 0 }, 1 }, { { 20, 10, 0 }, NavLayer::none }, { { 20, 20, 0 }, NavLayer::none }, { { 10, 20, 0 }, NavLayer::none } }
	}, 1.f);
	Navigation navigation(NavMesh(std::move(layers)));
	const Navigation::Walker inside { { 2, 5, 0 }, 1 };
	const glm::vec3 beyond { 12, 19, 0 };
	REQUIRE(navigation.Route(inside, beyond).back() == beyond);

	navigation.SetObstacle(7, { { 15, 10, 0 }, { -6, -1, 0 }, { 6, 1, 5 }, 0 });
	CHECK(navigation.Route(inside, beyond).back().y < 9);
	CHECK_FALSE(navigation.IsReachable(inside, beyond));
}

TEST_CASE("one that already stands close to an obstacle can walk away or along it") {
	const auto navigation = Field();
	const Navigation::Walker close { { 17.5f, 20, 0 }, 1 };
	CHECK(navigation.Route(close, { 5, 20, 0 }).size() == 1);
	CHECK(navigation.Route(close, { 17.5f, 30, 0 }).size() == 1);
	CHECK(navigation.Route(close, { 35, 20, 0 }).back() == glm::vec3(35, 20, 0));
}

TEST_CASE("an obstacle on a bridge overhead is not in the way below") {
	auto navigation = Field();
	navigation.SetObstacle(7, { { 20, 20, 15 }, { -2, -2, 0 }, { 2, 2, 5 }, 0 });
	CHECK(navigation.Route(west, { 35, 20, 0 }).size() == 1);
}
