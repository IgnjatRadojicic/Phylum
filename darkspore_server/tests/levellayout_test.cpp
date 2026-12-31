#include <doctest/doctest.h>

#include "game/levellayout.h"
#include "utils/functions.h"

#include <algorithm>
#include <set>
#include <vector>

using namespace Game;

static LevelLayout::Option In(std::string_view group, float weight = 2.f) {
	return { utils::hash_id(group), weight };
}

// Level 1-1's groups in the level file's order, without most of its ungrouped sets.
static const std::vector<LevelLayout::Option> levelOne {
	In("none", 1), // 0
	In("obelisks"), In("obelisks"), In("obelisks"), // 1
	In("objects"), In("objects"), In("objects"), // 4
	In("AI_SpikeB2"), In("AI_SpikeB2"), In("AI_SpikeB2"), // 7
	In("none", 1), // 10
	In("Horde"), In("Horde"), In("Horde", 5) // 11
};

TEST_CASE("a level uses every ungrouped set and one of each group") {
	for (uint32_t seed = 1; seed < 2000; ++seed) {
		const auto selected = LevelLayout::Select(levelOne, seed);
		REQUIRE(selected.size() == 6);
		CHECK(selected[0] == 0);
		CHECK(selected[1] == 10);

		std::set<uint32_t> groups;
		for (size_t i = 2; i < selected.size(); ++i) {
			groups.insert(levelOne[selected[i]].group);
		}
		CHECK(groups.size() == 4);
	}
}

TEST_CASE("the same seed selects the same sets, and the groups draw in the order of their hashes") {
	// Worked out by hand from the client's code (0x9d6340): Obelisk_2, Smart_Objects_2, SpikeB2c, Horde_1.
	const auto selected = LevelLayout::Select(levelOne, 0xE0403B58);
	CHECK(std::set<size_t>(selected.begin(), selected.end()) == std::set<size_t> { 0, 10, 2, 5, 9, 11 });
	CHECK(selected == LevelLayout::Select(levelOne, 0xE0403B58));
}

TEST_CASE("a heavier set is selected more often") {
	int heavy = 0;
	constexpr int rolls = 20000;
	for (int i = 0; i < rolls; ++i) {
		const auto selected = LevelLayout::Select(levelOne, static_cast<uint32_t>(i) * 2654435761u + 1);
		heavy += static_cast<int>(std::ranges::count(selected, size_t { 13 }));
	}
	CHECK(heavy / static_cast<double>(rolls) == doctest::Approx(5.0 / 9).epsilon(0.05));
}

TEST_CASE("a rolled seed is never one the client replaces") {
	CHECK(LevelLayout::IsAutomatic(0));
	CHECK(LevelLayout::IsAutomatic(0xFFFFFFFF));
	CHECK_FALSE(LevelLayout::IsAutomatic(LevelLayout::RollSeed()));
}

TEST_CASE("a seed is rolled until its layout will do") {
	const auto hasNoHorde = [](uint32_t seed) { return std::ranges::count(LevelLayout::Select(levelOne, seed), size_t { 13 }) == 1; };
	for (int i = 0; i < 50; ++i) {
		CHECK(hasNoHorde(LevelLayout::RollSeed(hasNoHorde)));
	}
	CHECK_FALSE(LevelLayout::IsAutomatic(LevelLayout::RollSeed([](uint32_t) { return false; })));
}
