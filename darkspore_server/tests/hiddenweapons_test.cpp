
// Include
#include <doctest/doctest.h>

#include "game/hiddenweapons.h"

using Game::HiddenWeapons;
using Game::ItemPiece;
using Game::ItemRoller;
using Game::ItemTables;
using SporeNet::PartRarity;

namespace {
	ItemPiece Weapon(uint16_t id, uint32_t minLevel) {
		return { .id = id, .minLevel = minLevel, .maxLevel = 1000, .isUnique = true, .partTypes = { "weapon" }, .scienceTypes = { "chrono" } };
	}
}

TEST_CASE("A hero's hidden weapon drops in place of the one that did, from the same level") {
	std::vector<ItemPiece> parts { Weapon(10785, 999), Weapon(10786, 131), Weapon(10787, 999), Weapon(10810, 141), Weapon(10811, 999),
		Weapon(10820, 151), Weapon(10821, 999), Weapon(10834, 131), Weapon(10835, 999) };
	HiddenWeapons::Offer(parts);
	CHECK(parts[0].minLevel == 999); // No weapon of a pair
	CHECK(parts[2].minLevel == 131);
	CHECK(parts[4].minLevel == 141);
	CHECK(parts[6].minLevel == 151);
	CHECK(parts[8].minLevel == 131);
	for (const size_t old : { 1, 3, 5, 7 }) {
		CHECK(parts[old].minLevel == 999);
	}
}

TEST_CASE("Data that lets the hidden weapons drop already stays as it is") {
	std::vector<ItemPiece> parts { Weapon(10786, 999), Weapon(10787, 131), Weapon(10789, 999), Weapon(10834, 131) };
	HiddenWeapons::Offer(parts);
	CHECK(parts[0].minLevel == 999);
	CHECK(parts[1].minLevel == 131);
	CHECK(parts[2].minLevel == 999); // Its pair is missing

	std::vector<ItemPiece> none;
	HiddenWeapons::Offer(none);
	CHECK(none.empty());
}

TEST_CASE("Only the second weapon of a pair is rolled") {
	ItemTables tables { .parts = { Weapon(10786, 131), Weapon(10787, 999) }, .prefixes = {}, .suffixes = { Weapon(10203, 1) } };
	HiddenWeapons::Offer(tables.parts);
	// Weapons are the fourth of the types on 1-1. Whatever the dice say, one weapon is left to choose from.
	const auto roll = [&tables](size_t which, uint32_t level) {
		return ItemRoller(tables, [which](size_t count) { return count == 4 ? size_t { 3 } : which % count; }).Roll(1, level, PartRarity::Unique);
	};
	for (const size_t which : { 0, 1, 2, 3 }) {
		const auto weapon = roll(which, 131);
		REQUIRE(weapon);
		CHECK(weapon->part == 10787);
	}
	CHECK_FALSE(roll(1, 130));
}
