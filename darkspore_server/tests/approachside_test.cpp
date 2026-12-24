// Include
#include <doctest/doctest.h>

#include "game/approachside.h"

#include <cmath>
#include <set>

using Game::ChooseApproach;

namespace {
	constexpr float beside = 2.5f; // Where one that bites stops
	constexpr float shooting = 15.f;

	float SideOf(uint32_t agent, uint32_t attempt) {
		return ChooseApproach(agent, attempt, beside, 10).angle;
	}
}

TEST_CASE("four that bite take four sides, all on the near half") {
	std::set<float> sides;
	for (uint32_t agent = 40; agent < 44; ++agent) {
		sides.insert(SideOf(agent, 0));
		CHECK(std::abs(SideOf(agent, 0)) <= 1.5f);
		CHECK(ChooseApproach(agent, 0, beside, 10).distance == beside);
	}
	CHECK(sides.size() == 4);
}

TEST_CASE("one that cannot reach its side goes straight, then around") {
	CHECK(SideOf(41, 1) == 0.f);
	std::set<float> sides;
	for (uint32_t attempt = 1; attempt < 8; ++attempt) {
		sides.insert(SideOf(41, attempt));
	}
	CHECK(sides.size() == 7);
	CHECK(*sides.rbegin() == 3.f); // Almost behind it
	CHECK(SideOf(41, 8) == SideOf(41, 0));
}

TEST_CASE("one that shoots goes straight at its target") {
	for (uint32_t agent = 40; agent < 44; ++agent) {
		const auto approach = ChooseApproach(agent, 0, shooting, 25);
		CHECK(approach.angle == 0.f);
		CHECK(approach.distance == shooting);
	}
}

TEST_CASE("one that shoots never walks away from its target") {
	for (float distanceNow = 5; distanceNow < 40; distanceNow += 0.5f) {
		for (uint32_t attempt = 0; attempt < 8; ++attempt) {
			CHECK(ChooseApproach(40, attempt, shooting, distanceNow).distance < distanceNow);
		}
	}
	// Up close and still something in the way: around it, like one that bites.
	CHECK(ChooseApproach(40, 0, shooting, 4.5f).angle != ChooseApproach(40, 1, shooting, 4.5f).angle);
}

TEST_CASE("one that shoots does not stay at a spot it cannot shoot from") {
	// A wall between them, and it stands a hair outside of the edge of its range.
	constexpr float atTheEdge = shooting + 0.01f;
	float last = ChooseApproach(65, 0, shooting, atTheEdge).distance;
	for (uint32_t attempt = 1; attempt < 3; ++attempt) {
		const auto approach = ChooseApproach(65, attempt, shooting, atTheEdge);
		CHECK(approach.angle == 0.f);
		CHECK(approach.distance < last - 1.f);
		last = approach.distance;
	}
	// Nearer did not help: around it.
	CHECK(ChooseApproach(65, 3, shooting, atTheEdge).angle != ChooseApproach(65, 4, shooting, atTheEdge).angle);
}
