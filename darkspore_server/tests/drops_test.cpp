
// Include
#include <doctest/doctest.h>

#include "game/crystalgrid.h"
#include "game/crystaltable.h"
#include "game/dropodds.h"
#include "game/itemlevel.h"
#include "game/itemroller.h"

using Game::CrystalGrid;
using Game::CrystalTable;
using Game::DropOdds;
using Game::ItemLevel;
using Game::ItemPiece;
using Game::ItemRoller;
using Game::ItemTables;
using Game::NpcType;
using SporeNet::PartRarity;

namespace {
	DropOdds Always(float roll) {
		return DropOdds([roll] { return roll; });
	}
}

TEST_CASE("A boss tries for more items and crystals, and a barrel for none") {
	CHECK(Always(0.f).ItemTries(NpcType::Minion, 1) == 1);
	CHECK(Always(0.f).ItemTries(NpcType::Boss, 1) == 3);
	CHECK(Always(0.99f).ItemTries(NpcType::Boss, 1) == 5);
	CHECK(Always(1.f).ItemTries(NpcType::Boss, 1) == 5);
	CHECK(Always(0.f).ItemTries(NpcType::Destructible, 1) == 0);
	CHECK(Always(0.4f).CrystalTries(NpcType::Boss, 1) == 1);
	CHECK(Always(0.6f).CrystalTries(NpcType::Boss, 1) == 2);
}

TEST_CASE("What is worth more drops more often") {
	CHECK(DropOdds::ItemChance(20, 1, 0.f) == doctest::Approx(0.09f));
	CHECK(DropOdds::ItemChance(20, 1, 0.5f) == doctest::Approx(0.135f));
	CHECK(DropOdds::CrystalChance(20, 0.f) == doctest::Approx(0.03f));
	CHECK(DropOdds::CrystalChance(5, 0.f) == 0.f); // Less than a whole percent
	CHECK(DropOdds::ItemChance(-1, 1, 0.f) == 0.f);
}

TEST_CASE("The first world has plain and uncommon items, the last all four kinds") {
	CHECK(Always(0.8f).ItemRarity(1) == PartRarity::Basic);
	CHECK(Always(1.f).ItemRarity(1) == PartRarity::Uncommon);
	CHECK(Always(0.95f).ItemRarity(18) == PartRarity::Rare);
	CHECK(Always(0.97f).ItemRarity(18) == PartRarity::Epic);
	CHECK(Always(0.97f).ItemRarity(99) == PartRarity::Epic);
}

TEST_CASE("One drop in four has DNA, more of it on later planets") {
	CHECK(Always(0.3f).DNA(20, 1, 0.f) == 0);
	// 20 worth, a tenth of it, four times because it is rare, 1.03 to the 11th, and 0.7 for the roll
	CHECK(Always(0.2f).DNA(20, 1, 0.f) == 8);
	CHECK(Always(0.2f).DNA(20, 72, 0.f) > 100);
	CHECK(Always(0.f).DNA(1, 1, 0.f) == 1);
	CHECK(Always(0.f).DNA(0, 1, 0.f) == 0);
}

TEST_CASE("A found item's level goes by the planet and its rarity, and a boss gives six more") {
	CHECK(ItemLevel::Of(1, PartRarity::Basic) == 6);
	CHECK(ItemLevel::Of(1, PartRarity::Uncommon) == 11);
	CHECK(ItemLevel::Of(4, PartRarity::Uncommon) == 14);
	CHECK(ItemLevel::Of(72, PartRarity::Epic) == 194);
	CHECK(ItemLevel::Of(72, PartRarity::Epic, 0, true) == 200);
	CHECK(ItemLevel::Of(0, PartRarity::Basic) == 5); // The tutorial
}

TEST_CASE("Crystals are drawn by weight from those of the level") {
	const CrystalTable table({ { "common", 1, 1000, 3 }, { "later", 50, 1000, 100 }, { "rare", 1, 1000, 1 }, { "never", 1, 1000, 0 } });
	CHECK(table.Pick(14, [] { return 0.f; })->noun == "common");
	CHECK(table.Pick(14, [] { return 0.8f; })->noun == "rare");
	CHECK(table.Pick(60, [] { return 0.5f; })->noun == "later");
	CHECK_FALSE(CrystalTable({}).Pick(14, [] { return 0.f; }));
}

TEST_CASE("Feet wait for the third world, and a basic item needs a basic suffix") {
	const auto piece = [](uint16_t id, std::string type, bool isBasic) {
		return ItemPiece { .id = id, .minLevel = 1, .maxLevel = 1000, .isBasic = isBasic, .partTypes = { std::move(type) }, .scienceTypes = { "bio" } };
	};
	const ItemTables tables { .parts = { piece(1, "foot", false), piece(2, "defense", false) }, .prefixes = {},
		.suffixes = { piece(3, "defense", false), piece(4, "defense", true), piece(5, "foot", false) } };
	const ItemRoller first(tables, [](size_t) { return 0; });
	const auto basic = first.Roll(2, 12, PartRarity::Basic);
	REQUIRE(basic);
	CHECK(basic->part == 2);
	CHECK(basic->suffix == 4);
	CHECK(first.Roll(2, 12, PartRarity::Uncommon)->suffix == 3);
	// No prefix fits, so there is no rare one.
	CHECK_FALSE(first.Roll(2, 12, PartRarity::Rare));

	// The type is the first choice, the last of all types.
	const ItemRoller lastType(tables, [](size_t count) { return count >= 5 && count != 5 ? count - 1 : size_t { 0 }; });
	CHECK_FALSE(lastType.Roll(72, 12, PartRarity::Uncommon)); // Hands, which this table lacks
}

TEST_CASE("The tutorial's obelisks give items of any science, as 1-1 does") {
	const auto piece = [](uint16_t id, std::string type) {
		return ItemPiece { .id = id, .minLevel = 5, .maxLevel = 1000, .isBasic = true, .partTypes = { std::move(type) }, .scienceTypes = { "cyber" } };
	};
	const ItemTables tables { .parts = { piece(1, "defense"), piece(2, "weapon") }, .prefixes = {}, .suffixes = { piece(3, "defense") } };
	const ItemRoller first(tables, [](size_t) { return 0; });
	const auto item = first.Roll(0, ItemLevel::Of(0, PartRarity::Basic), PartRarity::Basic);
	REQUIRE(item);
	CHECK(item->part == 1);
}

TEST_CASE("The grid opens slot by slot, and a crystal counts for each full line it is in") {
	CHECK(CrystalGrid::IsOpen(2, 0));
	CHECK_FALSE(CrystalGrid::IsOpen(3, 3));
	CHECK(CrystalGrid::IsOpen(3, 4));
	CHECK(CrystalGrid::IsOpen(6, 5));
	CHECK_FALSE(CrystalGrid::IsOpen(4, 5));
	CHECK(CrystalGrid::IsOpen(8, 9));
	CHECK_FALSE(CrystalGrid::IsOpen(9, 9));

	// The top row, the left column and the falling diagonal
	const auto counts = CrystalGrid::CountLines({ true, false, false, true, false, false, true, false });
	CHECK(counts[0] == 3);
	CHECK(counts[1] == 1);
	CHECK(counts[4] == 1);
	CHECK(counts[5] == 0);
}
