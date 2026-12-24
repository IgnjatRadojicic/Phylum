// Include
#include <doctest/doctest.h>

#include "game/spawnpoints.h"

using Game::SpawnPoints;
using Kind = SpawnPoints::Kind;
using Section = Game::EnemyRoster::Section;

namespace {
	void Add(SpawnPoints& points, const char* markerSet, Kind kind, const glm::vec3& position, Section section = Section::Any) {
		points.Add({ .position = position, .kind = kind, .section = section, .radius = 2.f, .markerSet = markerSet });
	}
}

TEST_CASE("a point counts once, nearest first") {
	SpawnPoints points;
	Add(points, "WandererA", Kind::Wanderer, { 30, 0, 0 });
	Add(points, "WandererA", Kind::Wanderer, { 10, 0, 0 });
	Add(points, "WandererA", Kind::Wanderer, { 90, 0, 0 });
	const auto taken = points.Take({}, 50.f);
	REQUIRE(taken.size() == 2);
	CHECK(taken.front().position.x == 10.f);
	CHECK(points.Take({}, 50.f).empty());
	CHECK(points.Take({ 90, 0, 0 }, 50.f).size() == 1);
}

TEST_CASE("spike points close together are one fight, also those still out of reach") {
	SpawnPoints points;
	Add(points, "SpikeA", Kind::Spike, { 40, 0, 0 });
	Add(points, "SpikeA", Kind::Spike, { 45, 0, 0 });
	Add(points, "SpikeA", Kind::Spike, { 55, 0, 0 });
	Add(points, "SpikeA2", Kind::Spike, { 10, 0, 0 });
	Add(points, "WandererA", Kind::Wanderer, { 41, 0, 0 });
	CHECK(points.Take({}, 50.f).size() == 3);
	CHECK(points.Take({ 55, 0, 0 }, 50.f).empty());
}

TEST_CASE("a spike that touches a horde's area takes its whole set along") {
	SpawnPoints points;
	Add(points, "Spike_1a", Kind::Spike, { 16.5, 0, 0 });
	Add(points, "Spike_1a", Kind::Spike, { 40, 0, 0 });
	Add(points, "Spike_2a", Kind::Spike, { 17.5, 0, 0 });
	Add(points, "Wander", Kind::Wanderer, { 0, 0, 0 });
	points.RemoveSetsTouching({ 0, 0, 0 }, 15.f);
	const auto left = points.Take({ 0, 0, 0 }, 100.f);
	REQUIRE(left.size() == 2);
	CHECK(left[0].markerSet == "Wander");
	CHECK(left[1].markerSet == "Spike_2a");
}

TEST_CASE("a place is in the section of the nearest wanderer point, also once that is used up") {
	SpawnPoints points;
	Add(points, "Wander", Kind::Wanderer, { 0, 0, 0 }, Section::A);
	Add(points, "Wander", Kind::Wanderer, { 100, 0, 0 }, Section::B);
	points.Take({ 100, 0, 0 }, 10.f);
	CHECK(points.SectionAt({ 80, 0, 0 }) == Section::B);
	CHECK(points.SectionAt({ 20, 0, 0 }) == Section::A);
	CHECK(SpawnPoints().SectionAt({ 0, 0, 0 }) == Section::Any);
}
