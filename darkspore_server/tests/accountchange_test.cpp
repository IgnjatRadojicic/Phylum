
// Include
#include <doctest/doctest.h>

#include "launcherorder.h"

#include "game/itemroller.h"
#include "sporenet/accountchange.h"
#include "sporenet/vendor.h"

#include <array>
#include <ostream>
#include <string>

using namespace SporeNet;

namespace {
	const std::string answer = "0123456789abcdef0123456789abcdef";
	const std::string number = "fedcba9876543210fedcba9876543210";

	std::optional<ChangeOrder> Parse(const std::string& what) {
		const auto order = ParseLauncherOrder("change me-1@server.local " + answer + " " + number + " " + what);
		const auto* change = order ? std::get_if<ChangeOrder>(&*order) : nullptr;
		return change ? std::optional(*change) : std::nullopt;
	}

	Parts MakeParts(uint32_t count) {
		Parts parts;
		for (uint32_t i = 0; i < count; ++i) {
			Part part(268);
			part.SetLevel(30);
			parts.AddPart(part);
		}
		return parts;
	}
}

TEST_CASE("The launcher asks for a change to an account") {
	const auto hero = Parse("give-hero 1667741389 An admin gave you Blitz Alpha.");
	REQUIRE(hero);
	CHECK(hero->account == "me-1@server.local");
	CHECK(hero->answer == answer);
	CHECK(hero->change.number == number);
	CHECK(hero->change.kind == ChangeKind::GiveHero);
	CHECK(hero->change.what == 1667741389);
	CHECK(hero->text == "An admin gave you Blitz Alpha.");

	const auto item = Parse("give-item 268 30 3 An admin gave you an item.");
	REQUIRE(item);
	CHECK(item->change.kind == ChangeKind::GiveItem);
	CHECK(item->change.what == 268);
	CHECK(item->change.level == 30);
	CHECK(item->change.rarity == PartRarity::Epic);

	const auto named = Parse("give-named 10270 40 4 An admin gave you an item.");
	REQUIRE(named);
	CHECK(named->change.kind == ChangeKind::GiveNamedItem);
	CHECK(named->change.what == 10270);

	CHECK(Parse("take-hero 5 Gone.")->change.kind == ChangeKind::TakeHero);
	CHECK(Parse("take-item 5 Gone.")->change.kind == ChangeKind::TakeItem);
	CHECK(Parse("give-pick Choose a hero.")->change.kind == ChangeKind::GiveHeroPick);
}

TEST_CASE("A change that is not exactly in the agreed form is not made") {
	for (const auto* wrong : { "", "give-hero", "give-hero 5", "give-hero -5 Text", "give-hero x Text", "give-pick", "give-item 268 30 Text", "give-item 268 30 7 Text",
			"give-item 70000 30 3 Text", "give-item 268 70000 3 Text", "take-all 5 Text", "give-hero 5 Two\nlines" }) {
		CAPTURE(wrong);
		CHECK_FALSE(Parse(wrong));
	}
	CHECK_FALSE(Parse("give-pick " + std::string(201, 'x')));
	CHECK_FALSE(ParseLauncherOrder("change me-1@server.local " + answer + " short give-pick Text"));
}

TEST_CASE("The host takes only what nobody wears") {
	auto parts = MakeParts(3);
	REQUIRE(parts.Equip(7, std::array { 1u }));
	CHECK(parts.Take(1) == ChangeAnswer::Worn);
	CHECK(parts.Take(9) == ChangeAnswer::NotThere);
	CHECK(parts.Take(2) == ChangeAnswer::Done);
	CHECK(parts.Take(2) == ChangeAnswer::NotThere);
	CHECK(parts.size() == 2);

	// The game still shows it, and somebody puts it on.
	CHECK_FALSE(parts.Equip(7, std::array { 1u, 2u }));
	CHECK(parts.Find(1)->GetEquippedToCreatureId() == 7);
}

TEST_CASE("Selling what was just taken, and buying it back, is answered with yes and does nothing") {
	const Vendor vendor({});
	auto parts = MakeParts(3);
	Buyer buyer { .dna = 100, .level = 10, .inventorySize = 5 };
	REQUIRE(parts.Take(2) == ChangeAnswer::Done);

	CHECK(vendor.Trade("s2", parts, buyer));
	CHECK(buyer.dna == 100);
	CHECK(vendor.Trade("f2;s1", parts, buyer)); // The others are sold as ever
	CHECK(buyer.dna == 125);
	CHECK(vendor.Trade("b2", parts, buyer));
	CHECK(buyer.dna == 125);
	CHECK_FALSE(parts.Find(2));
	CHECK_FALSE(vendor.Trade("s99", parts, buyer)); // Never there
}

TEST_CASE("A change's number is saved with the account") {
	ChangeReceipts receipts;
	pugi::xml_document empty;
	receipts.Write(empty);
	CHECK_FALSE(empty.child("changes"));

	receipts.Add(number);
	pugi::xml_document document;
	auto user = document.append_child("user");
	receipts.Write(user);
	ChangeReceipts loaded;
	loaded.Read(user);
	CHECK(loaded.Has(number));
	CHECK_FALSE(loaded.Has(answer));

	for (int i = 0; i < 200; ++i) {
		loaded.Add(std::to_string(i));
	}
	CHECK_FALSE(loaded.Has(number));
	CHECK(loaded.Has("199"));
}

TEST_CASE("An item to give has the body part that was asked for") {
	const Game::ItemPiece plain { .id = 1, .minLevel = 5, .maxLevel = 20, .partTypes = { "offense" }, .scienceTypes = { "bio" } };
	auto unique = plain;
	unique.id = 2;
	unique.isUnique = true;
	const Game::ItemPiece suffix { .id = 7, .maxLevel = 100, .scienceTypes = { "bio" } };
	const Game::ItemTables tables { .parts = { plain, unique }, .prefixes = {}, .suffixes = { suffix } };
	const Game::ItemRoller roller(tables, [](size_t) { return size_t { 0 }; });

	const auto item = roller.RollFor(1, 10, PartRarity::Uncommon);
	REQUIRE(item);
	CHECK(item->part == 1);
	CHECK(item->suffix == 7);
	CHECK(item->level == 10);

	CHECK_FALSE(roller.RollFor(3, 10, PartRarity::Uncommon));
	CHECK_FALSE(roller.RollFor(1, 21, PartRarity::Uncommon));
	CHECK_FALSE(roller.RollFor(1, 10, PartRarity::Unique));
	CHECK_FALSE(roller.RollFor(2, 10, PartRarity::Uncommon));
	CHECK_FALSE(roller.RollFor(1, 10, PartRarity::Rare)); // No prefix for it
}
