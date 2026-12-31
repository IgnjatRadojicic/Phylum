
// Include
#include <doctest/doctest.h>

#include "game/databalance.h"
#include "utils/functions.h"

using Game::DataBalance;

namespace {
	float After(const char* creature, const char* tag) {
		pugi::xml_document document;
		REQUIRE(document.load_string("<classattributes><baseHealth>20</baseHealth><baseEnergyDefense>800</baseEnergyDefense></classattributes>"));
		const auto node = document.child("classattributes");
		DataBalance::ApplyToClassAttributes(utils::hash_id(creature), node);
		return node.child(tag).text().as_float();
	}
}

TEST_CASE("Haunts and the Nomads' pets are larger enemies, and three weapons make effects last longer") {
	pugi::xml_document document;
	REQUIRE(document.load_string("<x><mNPCType>0</mNPCType><npcRank>0</npcRank><channelTime>12</channelTime><buffDuration>0</buffDuration></x>"));
	const auto node = document.child("x");
	DataBalance::ApplyToNonPlayerClass(utils::hash_id("NomadBasic.NonPlayerClass"), node);
	DataBalance::ApplyToSuffix(10093, node);
	CHECK(node.child("mNPCType").text().as_uint() == 0);
	CHECK(node.child("channelTime").text().as_float() == 12.f);
	DataBalance::ApplyToNonPlayerClass(utils::hash_id("NocturnaSpecialHaunt_2.NonPlayerClass"), node);
	DataBalance::ApplyToSuffix(10096, node);
	CHECK(node.child("mNPCType").text().as_uint() == 5);
	CHECK(node.child("npcRank").text().as_uint() == 5);
	CHECK(node.child("channelTime").text().as_float() == 0.f);
	CHECK(node.child("buffDuration").text().as_float() == 12.f);
}

TEST_CASE("Only the creatures of the list get other values, and only those that are named") {
	CHECK(After("CitadelBasicGunner_3.ClassAttributes", "baseHealth") == 18.f);
	CHECK(After("CitadelBasicGunner_3.ClassAttributes", "baseEnergyDefense") == 680.f);
	CHECK(After("CitadelBasicGunner.ClassAttributes", "baseHealth") == 20.f);
	CHECK(After("VerdanthSpecialThree_2.ClassAttributes", "baseHealth") == 110.f);
	CHECK(After("VerdanthSpecialThree_2.ClassAttributes", "baseEnergyDefense") == 800.f);
}
