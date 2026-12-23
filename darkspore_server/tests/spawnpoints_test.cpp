// Include
#include <doctest/doctest.h>

#include "game/spawnpoints.h"

using Game::SpawnPoints;
using Kind = SpawnPoints::Kind;
using Section = Game::EnemyRoster::Section;

TEST_CASE("marker set names give the section") {
	CHECK(SpawnPoints::SectionOf("zelems_1_AI_WandererB.Markerset") == Section::B);
	CHECK(SpawnPoints::SectionOf("cryos_1_AI_Wanderers_C.Markerset") == Section::C);
	CHECK(SpawnPoints::SectionOf("zelems_1_AI_SpikeB2c.Markerset") == Section::B);
	CHECK_FALSE(SpawnPoints::SectionOf("cryos_1_AI_Spike_8c.Markerset"));
	CHECK_FALSE(SpawnPoints::SectionOf("cryos_2_obelisk_layer_1.Markerset"));
}

TEST_CASE("a point without a section takes the nearest wanderer point's") {
	SpawnPoints points;
	points.Add("x_AI_Wanderers_A", Kind::Wanderer, { 0, 0, 0 });
	points.Add("x_AI_Wanderers_B", Kind::Wanderer, { 100, 0, 0 });
	points.Add("x_AI_Spike_1a", Kind::Spike, { 80, 0, 0 });
	points.FillSections();
	const auto taken = points.Take({ 80, 0, 0 }, 5.f);
	REQUIRE(taken.size() == 1);
	CHECK(taken.front().section == Section::B);
}

TEST_CASE("a point counts once, nearest first") {
	SpawnPoints points;
	points.Add("WandererA", Kind::Wanderer, { 30, 0, 0 });
	points.Add("WandererA", Kind::Wanderer, { 10, 0, 0 });
	points.Add("WandererA", Kind::Wanderer, { 90, 0, 0 });
	const auto taken = points.Take({}, 50.f);
	REQUIRE(taken.size() == 2);
	CHECK(taken.front().position.x == 10.f);
	CHECK(points.Take({}, 50.f).empty());
	CHECK(points.Take({ 90, 0, 0 }, 50.f).size() == 1);
}

TEST_CASE("spike points close together are one fight, also those still out of reach") {
	SpawnPoints points;
	points.Add("SpikeA", Kind::Spike, { 40, 0, 0 });
	points.Add("SpikeA", Kind::Spike, { 45, 0, 0 });
	points.Add("SpikeA", Kind::Spike, { 55, 0, 0 });
	points.Add("SpikeA2", Kind::Spike, { 10, 0, 0 });
	points.Add("WandererA", Kind::Wanderer, { 41, 0, 0 });
	CHECK(points.Take({}, 50.f).size() == 3);
	CHECK(points.Take({ 55, 0, 0 }, 50.f).empty());
}

TEST_CASE("points in a horde's area are left out, but still say what section it is in") {
	SpawnPoints points;
	points.Add("zelems_1_AI_WandererB", SpawnPoints::Kind::Wanderer, { 0, 0, 0 });
	points.Add("zelems_1_AI_SpikeB2", SpawnPoints::Kind::Spike, { 50, 0, 0 });
	points.FillSections();
	points.RemoveWithin(Game::TriggerArea::Sphere({ 0, 0, 0 }, 15.f));
	CHECK(points.Take({ 0, 0, 0 }, 20.f).empty());
	CHECK(points.Take({ 50, 0, 0 }, 20.f).size() == 1);
	CHECK(points.SectionAt({ 0, 0, 0 }) == Game::EnemyRoster::Section::B);
}
