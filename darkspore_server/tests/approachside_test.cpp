// Include
#include <doctest/doctest.h>

#include "game/approachside.h"

#include <cmath>
#include <set>

using Game::ApproachSide;

namespace {
	constexpr float beside = 2.5f; // Where one that bites stops
}

TEST_CASE("four agents take four sides, all on the near half") {
	std::set<float> sides;
	for (uint32_t agent = 40; agent < 44; ++agent) {
		sides.insert(ApproachSide(agent, 0, beside));
		CHECK(std::abs(ApproachSide(agent, 0, beside)) <= 1.5f);
	}
	CHECK(sides.size() == 4);
}

TEST_CASE("one that cannot reach its side goes straight, then around") {
	CHECK(ApproachSide(41, 1, beside) == 0.f);
	std::set<float> sides;
	for (uint32_t attempt = 1; attempt < 8; ++attempt) {
		sides.insert(ApproachSide(41, attempt, beside));
	}
	CHECK(sides.size() == 7);
	CHECK(*sides.rbegin() == 3.f); // Almost behind it
	CHECK(ApproachSide(41, 8, beside) == ApproachSide(41, 0, beside));
}

TEST_CASE("one that shoots from afar still comes from its own side, but does not walk around its target") {
	constexpr float stopDistance = 16.f;
	std::set<float> sides;
	for (uint32_t agent = 40; agent < 44; ++agent) {
		sides.insert(ApproachSide(agent, 0, stopDistance));
		CHECK(std::abs(ApproachSide(agent, 0, stopDistance)) * stopDistance <= 6.f);
	}
	CHECK(sides.size() == 4);
}
