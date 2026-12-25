// Include
#include <doctest/doctest.h>

#include "sporenet/shipupgrades.h"
#include "sporenet/squad.h"

using namespace SporeNet;

namespace {
	Account Player(uint32_t level, uint32_t dna) {
		Account account;
		account.level = level;
		account.dna = dna;
		account.unlockPveDecks = 1;
		account.unlockInventory = 180;
		return account;
	}
}

TEST_CASE("An upgrade needs its level and its price") {
	constexpr uint32_t secondSquad = 36;
	auto young = Player(5, 1000);
	CHECK_FALSE(ShipUpgrades::Buy(young, secondSquad));
	auto poor = Player(6, 499);
	CHECK_FALSE(ShipUpgrades::Buy(poor, secondSquad));
	CHECK(poor.dna == 499);

	auto ready = Player(6, 600);
	CHECK(ShipUpgrades::Buy(ready, secondSquad));
	CHECK(ready.dna == 100);
	CHECK(ready.unlockPveDecks == 2);
}

TEST_CASE("Upgrades come one after the other, and only once") {
	constexpr uint32_t firstStats = 8, secondStats = 9;
	auto player = Player(50, 1000);
	CHECK_FALSE(ShipUpgrades::Buy(player, secondStats));
	CHECK(ShipUpgrades::Buy(player, firstStats));
	CHECK_FALSE(ShipUpgrades::Buy(player, firstStats));
	CHECK(ShipUpgrades::Buy(player, secondStats));
	CHECK(player.unlockStats == 2);
	CHECK(player.dna == 450);
}

TEST_CASE("The bag's upgrades say how much it holds") {
	constexpr uint32_t firstBag = 49;
	auto player = Player(13, 200);
	CHECK(ShipUpgrades::Buy(player, firstBag));
	CHECK(player.unlockInventory == 210);
	CHECK(player.unlockInventoryIdentify == 210);
}

TEST_CASE("The first squad is always open") {
	CHECK_FALSE(Squad(1).IsLocked(0));
	CHECK(Squad(2).IsLocked(1));
	CHECK_FALSE(Squad(2).IsLocked(2));
}

TEST_CASE("The squad for PvP is the first of its own kind") {
	const Squad squad(Squad::pvpId);
	CHECK(squad.IsForPvp());
	CHECK_FALSE(Squad(3).IsForPvp());
	CHECK(squad.GetSlot() == 1);
	CHECK(Squad(3).GetSlot() == 3);
	CHECK(squad.IsLocked(0));
	CHECK_FALSE(squad.IsLocked(1));
}

TEST_CASE("A squad keeps its empty places") {
	Squad squad(2);
	squad.SetCreatureId(0, 6);
	squad.SetCreatureId(2, 4);

	pugi::xml_document document;
	auto root = document.append_child("squads");
	squad.Write(root);
	Squad loaded;
	CHECK(loaded.Read(root.first_child()));
	CHECK(loaded.GetId() == 2);
	CHECK(loaded.GetCreatureIds() == std::array<uint32_t, 3> { 6, 0, 4 });
}
