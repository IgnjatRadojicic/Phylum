
// Include
#include <doctest/doctest.h>

#include "game/abilityitems.h"
#include "game/itempowers.h"
#include "utils/functions.h"

#include <algorithm>

using Game::AbilityItems;
using Game::AttributeType;
using Game::ItemPiece;
using Game::ItemRoller;
using Game::ItemTables;
using SporeNet::PartRarity;

namespace {
	// One piece of offense for Maldri's science and one of the game's own suffixes, for another.
	ItemTables Tables() {
		ItemTables tables;
		tables.parts = { { .id = 1, .minLevel = 1, .maxLevel = 1000, .isUnique = true, .partTypes = { "offense" }, .scienceTypes = { "chrono" } } };
		tables.suffixes = { { .id = 10211, .minLevel = 1, .maxLevel = 1000, .isUnique = true, .partTypes = { "offense" }, .scienceTypes = { "plasma" } },
			{ .id = 10245, .minLevel = 1, .maxLevel = 1000, .isUnique = true, .partTypes = { "offense" }, .scienceTypes = { "plasma" } } };
		AbilityItems::Add(tables.suffixes);
		return tables;
	}

	std::optional<Game::RolledItem> Roll(const ItemTables& tables, uint32_t level, bool hasNewItems = true) {
		return ItemRoller(tables, [](size_t) { return size_t { 0 }; }, hasNewItems).RollFor(1, level, PartRarity::Unique);
	}
}

TEST_CASE("The new ability items drop only for games that show them, each from its level") {
	const auto tables = Tables();
	CHECK_FALSE(Roll(tables, 200, false));
	CHECK_FALSE(Roll(tables, 30));
	REQUIRE(Roll(tables, 31));
	CHECK(Roll(tables, 31)->suffix == 10250); // The first of the two for this science from that level
}

TEST_CASE("A new ability item is known and counts") {
	const auto tables = Tables();
	CHECK(std::ranges::is_sorted(tables.suffixes, {}, &ItemPiece::id));
	const auto* const nexun = ItemTables::Find(tables.suffixes, 10271);
	REQUIRE(nexun);
	CHECK(nexun->values[static_cast<size_t>(AttributeType::CriticalRating)] == 35.f);
	REQUIRE(Game::FindItemPower(10270));
	CHECK(Game::FindItemPower(10270)->ability == utils::hash_id("QuantumState"));
	CHECK(Game::FindItemPower(10270)->rank == 5);
	CHECK(Game::FindItemPower(10271)->rank == 7);

	// Each new suffix has a power, and a pair of them the two ranks of one ability
	std::vector<ItemPiece> added;
	AbilityItems::Add(added);
	REQUIRE(added.size() % 2 == 0);
	for (size_t i = 0; i < added.size(); i += 2) {
		const auto* const first = Game::FindItemPower(added[i].id);
		const auto* const second = Game::FindItemPower(added[i + 1].id);
		REQUIRE(first);
		REQUIRE(second);
		CHECK(first->ability == second->ability);
		CHECK(first->rank == 5);
		CHECK(second->rank == 7);
	}
}

TEST_CASE("Data that has the items already keeps its own") {
	std::vector<ItemPiece> suffixes { { .id = 10270, .minLevel = 7 } };
	AbilityItems::Add(suffixes);
	const auto* const kept = ItemTables::Find(suffixes, 10270);
	REQUIRE(kept);
	CHECK(kept->minLevel == 7);
}

TEST_CASE("An item can be asked for by its name, also where it does not drop") {
	const auto tables = Tables();
	const ItemRoller roller(tables, [](size_t) { return size_t { 0 }; });
	const auto item = roller.RollNamed(10271, 41, PartRarity::Unique);
	REQUIRE(item);
	CHECK(item->suffix == 10271);
	CHECK(item->part == 1);
	CHECK_FALSE(roller.RollNamed(10271, 41, PartRarity::Rare)); // Such a name is on unique items only
	CHECK_FALSE(roller.RollNamed(10264, 41, PartRarity::Unique)); // No part of its science
	CHECK_FALSE(roller.RollNamed(10271, 40, PartRarity::Unique)); // From 41 on
	CHECK_FALSE(roller.RollNamed(5, 41, PartRarity::Unique));
}
