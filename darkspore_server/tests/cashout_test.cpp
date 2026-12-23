// Include
#include <doctest/doctest.h>

#include "game/cashoutrules.h"
#include "game/itemroller.h"

using Game::CashOutOdds;
using Game::CashOutRules;
using Game::ItemPiece;
using Game::ItemRoller;
using Game::ItemTables;
using SporeNet::PartRarity;

namespace {
	ItemPiece Piece(uint16_t id, uint32_t minLevel, bool isUnique, std::string partType) {
		return { .id = id, .minLevel = minLevel, .maxLevel = 1000, .isUnique = isUnique, .partTypes = { std::move(partType) },
			.classTypes = { "tempest" }, .scienceTypes = { "bio" } };
	}

	const ItemTables tables {
		.parts = { Piece(1, 6, false, "defense"), Piece(10001, 6, true, "defense"), Piece(10002, 66, true, "defense") },
		.prefixes = { Piece(5, 1, false, "nse"), Piece(6, 1, false, "weapon"), Piece(7, 1, false, "defense") },
		.suffixes = { Piece(3, 1, false, "defense"), Piece(10003, 1, true, "defense"), Piece(10004, 1, true, "foot") }
	};

	size_t First(size_t) { return 0; }
}

TEST_CASE("The first planet's item is of level 11, and every fourth planet gives six levels more") {
	CHECK(CashOutRules::ItemLevel(1, 1) == 11);
	CHECK(CashOutRules::ItemLevel(2, 2) == 13);
	CHECK(CashOutRules::ItemLevel(4, 1) == 20);
	CHECK(CashOutRules::ItemLevel(5, 1) == 21);
	CHECK(CashOutRules::ItemCount(3) == 3);
	CHECK(CashOutRules::ItemCount(9) == 4);
}

TEST_CASE("The highest rolls give the rarest items") {
	const CashOutOdds odds { .rare = 9, .epic = 2 };
	CHECK(CashOutRules::RarityOf(91, odds) == PartRarity::Unique);
	CHECK(CashOutRules::RarityOf(92, odds) == PartRarity::RareUnique);
	CHECK(CashOutRules::RarityOf(98, odds) == PartRarity::RareUnique);
	CHECK(CashOutRules::RarityOf(99, odds) == PartRarity::EpicUnique);
	CHECK(CashOutRules::RarityOf(100, {}) == PartRarity::Unique);
}

TEST_CASE("An item is a part of its level with improvements that fit it") {
	const ItemRoller roller(tables, First);
	const auto unique = roller.Roll(11, PartRarity::Unique);
	REQUIRE(unique);
	CHECK(unique->part == 10001);
	CHECK(unique->suffix == 10003);
	CHECK(unique->prefix == 0);

	// Two different prefixes, though the first one's name is cut off, and never the weapon's.
	const auto epic = roller.Roll(11, PartRarity::EpicUnique);
	REQUIRE(epic);
	CHECK(epic->prefix == 5);
	CHECK(epic->secondPrefix == 7);

	CHECK_FALSE(roller.Roll(2, PartRarity::Unique));
}

TEST_CASE("Prices grow three percent a level, in tens") {
	CHECK(ItemRoller::PriceOf(1) == 20);
	CHECK(ItemRoller::PriceOf(11) == 30);
	CHECK(ItemRoller::PriceOf(50) == 90);
}
