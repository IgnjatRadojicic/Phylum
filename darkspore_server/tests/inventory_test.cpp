
// Include
#include <doctest/doctest.h>

#include "sporenet/pay.h"
#include "sporenet/vendor.h"

#include <array>
#include <span>
#include <ostream>
#include <limits>

using namespace SporeNet;

namespace {
	Part MakePart(uint16_t level = 5) {
		Part part(268);
		part.SetLevel(level);
		return part;
	}

	Parts MakeParts(size_t count) {
		Parts parts;
		for (size_t i = 0; i < count; ++i) {
			parts.AddPart(MakePart());
		}
		return parts;
	}

	const Vendor vendor({ { .id = 0x11, .rigblock = 269, .suffix = 6, .itemLevel = 16, .price = 150, .playerLevel = 6 } });
	constexpr Buyer rich { .dna = 1000, .level = 10, .inventorySize = 5 };
}

TEST_CASE("Items keep their numbers, and a number is never given twice") {
	auto parts = MakeParts(2);
	Buyer buyer = rich;
	REQUIRE(vendor.Trade("s2", parts, buyer));
	parts.ForgetSold();

	pugi::xml_document document;
	auto root = document.append_child("user");
	parts.Write(root);
	Parts loaded;
	loaded.Read(root);
	loaded.AddPart(MakePart());
	CHECK(loaded.Find(1));
	CHECK_FALSE(loaded.Find(2));
	CHECK(loaded.Find(3));
}

TEST_CASE("Items saved before they had numbers get one, and are owned") {
	pugi::xml_document document;
	document.load_string("<user><parts><part><rigblock_asset_id>268</rigblock_asset_id><market_status>1</market_status></part></parts></user>");
	Parts parts;
	parts.Read(document.child("user"));
	REQUIRE(parts.Find(1));
	CHECK(parts.Find(1)->GetMarketStatus() == MarketStatus::Owned);
}

TEST_CASE("Equipping takes off what is not in the list") {
	auto parts = MakeParts(3);
	CHECK(parts.Equip(7, std::array { 1u, 2u }));
	CHECK(parts.Equip(7, std::array { 2u, 3u }));
	CHECK(parts.Find(1)->GetEquippedToCreatureId() == 0);
	CHECK(parts.Find(3)->GetEquippedToCreatureId() == 7);

	// Another hero wears it, and nobody has the other.
	CHECK_FALSE(parts.Equip(8, std::array { 1u, 3u }));
	CHECK_FALSE(parts.Equip(8, std::array { 99u }));
	CHECK(parts.Find(1)->GetEquippedToCreatureId() == 0);
}

TEST_CASE("Only an item that was never worn costs something to put on") {
	auto parts = MakeParts(3);
	for (const uint32_t id : { 1u, 2u, 3u }) {
		parts.Find(id)->SetLevel(30);
	}
	parts.Find(3)->SetIsFlair(true);
	CHECK(parts.PriceOfWearing(7, std::array { 1u }) == 50); // As the editor showed it
	CHECK(parts.PriceOfWearing(7, std::array { 1u, 2u, 3u }) == 100); // A detail is free
	CHECK(parts.PriceOfWearing(7, std::array { 1u, 1u }) == 50);
	CHECK(parts.PriceOfWearing(7, std::array { 99u }) == 0); // And Equip refuses it

	REQUIRE(parts.Equip(7, std::array { 1u }));
	CHECK(parts.PriceOfWearing(7, std::array { 1u }) == 0); // On already, as when only the paint changes
	CHECK(parts.PriceOfWearing(7, std::array { 1u, 2u }) == 50);
	REQUIRE(parts.Equip(7, std::span<const uint32_t>()));
	CHECK(parts.PriceOfWearing(8, std::array { 1u }) == 0); // Used
}

TEST_CASE("Nobody pays more DNA than they have, and it does not run over") {
	constexpr auto most = std::numeric_limits<uint32_t>::max();
	CHECK(SporeNet::Pay(100, 100) == 0);
	CHECK(SporeNet::Pay(100, 0) == 100);
	CHECK_FALSE(SporeNet::Pay(100, 101));
	CHECK(SporeNet::Pay(100, -50) == 150);
	CHECK(SporeNet::Pay(most - 10, -50) == most);
	CHECK(SporeNet::Pay(0, std::numeric_limits<int64_t>::min()) == most);
}

TEST_CASE("The shop sells its weapons to players of the level") {
	Parts parts;
	Buyer buyer = rich;
	const auto bought = vendor.Trade("p17", parts, buyer);
	REQUIRE(bought);
	REQUIRE(bought->size() == 1);
	CHECK(bought->front().GetId() == 1);
	CHECK(bought->front().GetLevel() == 16);
	CHECK(buyer.dna == 850);

	Buyer beginner { .dna = 1000, .level = 5, .inventorySize = 5 };
	CHECK_FALSE(vendor.Trade("p17", parts, beginner));
	Buyer full { .dna = 1000, .level = 10, .inventorySize = 1 };
	CHECK_FALSE(vendor.Trade("p17", parts, full));
	CHECK(parts.size() == 1);
}

TEST_CASE("Selling gives half the price, and the item can be bought back for it") {
	auto parts = MakeParts(1);
	Buyer buyer { .dna = 0, .inventorySize = 5 };
	REQUIRE(vendor.Trade("s1", parts, buyer));
	CHECK(buyer.dna == 10);
	CHECK_FALSE(vendor.Trade("s1", parts, buyer));

	// It takes more DNA than the price.
	CHECK_FALSE(vendor.Trade("b1", parts, buyer));
	buyer.dna = 11;
	CHECK(vendor.Trade("b1", parts, buyer));
	CHECK(buyer.dna == 1);
	CHECK(parts.Find(1)->GetMarketStatus() == MarketStatus::Owned);
}

TEST_CASE("An item found with a full bag is sold at once") {
	Parts parts;
	parts.AddPart(Part(1));
	Part found(2);
	found.SetLevel(1);

	Buyer owner { .dna = 0, .inventorySize = 2 };
	Vendor::SellIfNoRoom(found, parts, owner);
	CHECK(found.GetMarketStatus() == MarketStatus::Owned);

	owner.inventorySize = 1;
	Vendor::SellIfNoRoom(found, parts, owner);
	CHECK(found.GetMarketStatus() == MarketStatus::Sold);
	CHECK(owner.dna == 10);
}

TEST_CASE("What a hero wears cannot be sold") {
	auto parts = MakeParts(1);
	parts.Equip(7, std::array { 1u });
	Buyer buyer = rich;
	CHECK_FALSE(vendor.Trade("s1", parts, buyer));
}

TEST_CASE("A request is done as a whole or not at all") {
	auto parts = MakeParts(1);
	Buyer buyer = rich;
	CHECK_FALSE(vendor.Trade("s1;s9", parts, buyer));
	CHECK(buyer.dna == rich.dna);
	CHECK(parts.Find(1)->GetMarketStatus() == MarketStatus::Owned);
}

TEST_CASE("The client is told rarity and market status counted from one") {
	auto part = MakePart();
	part.SetRarity(SporeNet::PartRarity::Epic);

	pugi::xml_document document;
	auto root = document.append_child("parts");
	part.WriteApi(root, 1, false);
	CHECK(root.child("part").child("rarity").text().as_int() == 4);
	CHECK(root.child("part").child("market_status").text().as_int() == 1);
}

TEST_CASE("Items of a profile from Darkspin keep the reference that the heroes' pictures name them by") {
	pugi::xml_document document;
	document.load_string("<user><parts last_id=\"40\" origin=\"9\"><part><id>30</id><rigblock_asset_id>268</rigblock_asset_id></part></parts></user>");
	Parts parts;
	parts.Read(document.child("user"));
	parts.AddPart(MakePart());
	REQUIRE(parts.Find(30));
	CHECK(parts.Find(30)->GetReference() == 38654705694);
	CHECK(parts.Find(41)->GetReference() == 38654705705);
	CHECK(Part::IdOf("38654705694") == 30);
	CHECK(Part::IdOf("30") == 30);

	pugi::xml_document saved;
	auto root = saved.append_child("user");
	parts.Write(root);
	Parts loaded;
	loaded.Read(root);
	CHECK(loaded.Find(41)->GetReference() == 38654705705);
}
