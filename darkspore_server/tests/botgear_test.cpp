
// Include
#include <doctest/doctest.h>

#include "game/botgear.h"

#include <algorithm>
#include <random>

using Game::BotGear;
using Game::ItemPiece;
using Game::ItemSlot;
using Game::ItemTables;
using SporeNet::MarketStatus;
using SporeNet::Part;
using SporeNet::Parts;

namespace {
	constexpr uint32_t difficulty = 20; // From here on there are items for hands and feet

	ItemPiece MakePiece(uint16_t id, const char* kind, std::vector<std::string> sciences) {
		ItemPiece piece;
		piece.id = id;
		piece.maxLevel = 1000;
		piece.partTypes = { kind };
		piece.scienceTypes = std::move(sciences);
		return piece;
	}

	// For every part.
	ItemPiece MakeImprovement(uint16_t id) {
		auto piece = MakePiece(id, "", { "bio", "cyber" });
		piece.partTypes.clear();
		return piece;
	}

	const ItemTables tables { .parts = {
		MakePiece(1, "weapon", { "bio" }), MakePiece(2, "weapon", { "cyber" }), MakePiece(3, "grasper", { "bio" }),
		MakePiece(4, "foot", { "bio" }), MakePiece(5, "offense", { "bio", "cyber" })
	}, .prefixes = { MakeImprovement(11) }, .suffixes = { MakeImprovement(12) } };

	Part Own(uint16_t rigblock) {
		Part part(rigblock);
		part.SetLevel(77);
		return part;
	}

	size_t CountOf(const std::vector<Part>& gear, uint16_t rigblock) {
		return std::ranges::count(gear, rigblock, &Part::GetRigblockId);
	}

	BotGear MakeGear() {
		return BotGear(tables, [numbers = std::mt19937(1)](size_t count) mutable { return numbers() % count; });
	}
}

TEST_CASE("A bot's hero wears the player's own items, one for each place") {
	Parts owned;
	owned.AddPart(Own(1));
	owned.AddPart(Own(1));
	owned.AddPart(Own(5));

	const auto gear = MakeGear().Lend(owned, { .science = "bio" }, difficulty);
	CHECK(CountOf(gear, 1) == 1);
	CHECK(CountOf(gear, 5) == 1);
	CHECK(std::ranges::count(gear, 77, &Part::GetLevel) == 2);
	CHECK(owned.size() == 3); // They are copies
}

TEST_CASE("An item of another science is not lent") {
	Parts owned;
	owned.AddPart(Own(2));

	const auto gear = MakeGear().Lend(owned, { .science = "bio" }, difficulty);
	CHECK(CountOf(gear, 2) == 0);
	CHECK(CountOf(gear, 1) == 1); // Made for the level in its place
}

TEST_CASE("What the player has sold or not bought is not lent") {
	Parts owned;
	auto sold = Own(1);
	sold.SetMarketStatus(MarketStatus::Sold);
	owned.AddPart(sold);

	const auto gear = MakeGear().Lend(owned, { .science = "bio" }, difficulty);
	CHECK(std::ranges::none_of(gear, [](const Part& part) { return part.GetLevel() == 77; }));
}

TEST_CASE("A hero without hands or feet gets nothing for them") {
	Parts owned;
	owned.AddPart(Own(3));
	owned.AddPart(Own(4));

	const auto gear = MakeGear().Lend(owned, { .science = "bio", .hasHands = false, .hasFeet = false }, difficulty);
	CHECK(CountOf(gear, 3) == 0);
	CHECK(CountOf(gear, 4) == 0);
	CHECK(CountOf(MakeGear().Lend(owned, { .science = "bio" }, difficulty), 3) == 1);
}

TEST_CASE("Places without any item of the level stay empty") {
	const auto gear = MakeGear().Lend(Parts(), { .science = "bio" }, 1);
	CHECK(CountOf(gear, 3) == 0);
	CHECK(CountOf(gear, 4) == 0);
}

TEST_CASE("The roller makes hand and foot parts only from their level on") {
	using Game::ItemRoller;
	CHECK(ItemRoller::Makes(ItemSlot::Weapon, 1));
	CHECK(!ItemRoller::Makes(ItemSlot::Foot, 8));
	CHECK(ItemRoller::Makes(ItemSlot::Foot, 9));
	CHECK(!ItemRoller::Makes(ItemSlot::Hand, 16));
	CHECK(ItemRoller::Makes(ItemSlot::Hand, 17));
}
