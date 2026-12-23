// Include
#include <doctest/doctest.h>

#include "game/approachside.h"

#include <cmath>
#include <set>

using Game::ApproachSide;

TEST_CASE("four agents take four sides, all on the near half") {
	std::set<float> sides;
	for (uint32_t agent = 40; agent < 44; ++agent) {
		sides.insert(ApproachSide(agent, 0));
		CHECK(std::abs(ApproachSide(agent, 0)) <= 1.5f);
	}
	CHECK(sides.size() == 4);
}

TEST_CASE("one that cannot reach its side goes straight, then around") {
	CHECK(ApproachSide(41, 1) == 0.f);
	std::set<float> sides;
	for (uint32_t attempt = 1; attempt < 8; ++attempt) {
		sides.insert(ApproachSide(41, attempt));
	}
	CHECK(sides.size() == 7);
	CHECK(*sides.rbegin() == 3.f); // Almost behind it
	CHECK(ApproachSide(41, 8) == ApproachSide(41, 0));
}
