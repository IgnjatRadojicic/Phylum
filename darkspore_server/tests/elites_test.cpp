#include "game/elites.h"

#include <doctest/doctest.h>
#include <pugixml.hpp>

#include <set>

using Game::EliteDraw;
using Game::EliteTuning;

namespace {
	constexpr uint32_t beforeMinions = 4;
	constexpr uint32_t beforeSpecials = 12;
	constexpr uint32_t both = 13;

	// Every enemy that may be an elite is one.
	EliteTuning Always() {
		const EliteTuning::Chance sure { 1.f, 2, 3 };
		return EliteTuning(std::vector<EliteTuning::Level>(both + 1, { sure, sure }));
	}
}

TEST_CASE("Elite chances are read by difficulty") {
	pugi::xml_document document;
	document.load_string(R"(
		<elitenpcglobals><perLevelTuning>
			<entry><minAffixes>0</minAffixes><chanceToSpawn>0</chanceToSpawn></entry>
			<entry>
				<minAffixes>1</minAffixes><maxAffixes>2</maxAffixes><chanceToSpawn>0.006</chanceToSpawn>
				<specialMinAffixes>2</specialMinAffixes><specialMaxAffixes>4</specialMaxAffixes><specialChanceToSpawn>0.02</specialChanceToSpawn>
			</entry>
		</perLevelTuning></elitenpcglobals>)");
	const auto tuning = EliteTuning::FromXml(document.child("elitenpcglobals"));

	const auto minion = tuning.ForMinion(both); // Past the end is the last one
	CHECK(minion.toSpawn == doctest::Approx(0.006f));
	CHECK(minion.minAffixes == 1);
	CHECK(minion.maxAffixes == 2);

	const auto special = tuning.ForSpecial(both);
	CHECK(special.toSpawn == doctest::Approx(0.02f));
	CHECK(special.minAffixes == 2);
	CHECK(special.maxAffixes == 4);
}

TEST_CASE("Elites start at a difficulty of their own for minions and specials") {
	std::mt19937 random(1);
	CHECK(EliteDraw(Always(), beforeMinions, random).Draw(false) == EliteDraw::Outcome::Common);
	CHECK(EliteDraw(Always(), beforeSpecials, random).Draw(false) == EliteDraw::Outcome::Elite);
	CHECK(EliteDraw(Always(), beforeSpecials, random).Draw(true) == EliteDraw::Outcome::Common);
	CHECK(EliteDraw(Always(), both, random).Draw(true) != EliteDraw::Outcome::Common);
}

TEST_CASE("A special now and then gives way to an elite minion, and a minion never does") {
	std::mt19937 random(2);
	EliteDraw draw(Always(), both, random);
	constexpr int tries = 5000;
	int replaced = 0;
	for (int i = 0; i < tries; ++i) {
		replaced += draw.Draw(true) == EliteDraw::Outcome::EliteMinionInstead;
		CHECK(draw.Draw(false) == EliteDraw::Outcome::Elite);
	}
	CHECK(replaced == doctest::Approx(tries * 0.02).epsilon(0.3));
}

TEST_CASE("An elite's affixes are different ones, as many as its difficulty says") {
	std::mt19937 random(3);
	EliteDraw draw(Always(), both, random);
	const std::vector<uint32_t> affixes { 10, 20, 30, 40, 50 };
	std::set<size_t> counts;
	for (int i = 0; i < 100; ++i) {
		const auto drawn = draw.DrawAffixes(false, affixes);
		CHECK(std::set(drawn.begin(), drawn.end()).size() == drawn.size());
		counts.insert(drawn.size());
	}
	CHECK(counts == std::set<size_t> { 2, 3 });
	CHECK(draw.DrawAffixes(false, {}).empty());
}

TEST_CASE("stars add to the chance of an elite") {
	std::mt19937 random(5);
	const EliteTuning::Chance never { 0.f, 1, 1 };
	const EliteTuning tuning(std::vector<EliteTuning::Level>(both + 1, { never, never }));
	EliteDraw plain(tuning, both, random), starred(tuning, both, random, 1.f);
	for (int i = 0; i < 20; ++i) {
		CHECK(plain.Draw(false) == EliteDraw::Outcome::Common);
		CHECK(starred.Draw(false) == EliteDraw::Outcome::Elite);
	}
}
