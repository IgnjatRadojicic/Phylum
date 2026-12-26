// Include
#include <doctest/doctest.h>

#include "game/abilitytexts.h"
#include "utils/functions.h"

using Game::AbilityTexts;

TEST_CASE("a script says where an ability's texts are, whatever else it asks the game for") {
	AbilityTexts texts;
	CHECK(texts.Read(R"(
		require("Abilities!template_ability_melee.lua")
		nAbility_Strike = nAbility_Melee_Template:new()
		nAbility_Strike.descriptors = nBit.Or(nDescriptors.IsMelee, nDescriptors.IsBasic)
		nAbility_Strike.cooldown = { nUtil.Seconds(1) * 2, 3 }
		nAbility_Strike.localizedGroup = nUtil.SPID("Blitz")
		nAbility_Strike.localizedName = nUtil.ToGUID("0x08a64f51")
		nAbility_Strike.localizedDescription = nUtil.ToGUID("0x08a64f52")
		nAbility.RegisterAbility("Strike", nAbility_Strike)
	)"));

	const auto* text = texts.Find(utils::hash_id("Strike"));
	REQUIRE(text);
	CHECK(text->table == 0xdf75b8ce);
	CHECK(text->name == 0x08a64f51);
	CHECK(text->description == 0x08a64f52);
	CHECK(texts.Find(utils::hash_id("Other")) == nullptr);
}

TEST_CASE("one made from another has its texts until it says its own") {
	AbilityTexts texts;
	CHECK(texts.Read(R"(
		nFirst = nTemplate:new()
		nFirst.localizedGroup = nUtil.SPID("Blitz")
		nFirst.localizedName = nUtil.ToGUID("0x00000001")
		nAbility.RegisterAbility("First", nFirst)
	)"));
	CHECK(texts.Read(R"(
		nSecond = nFirst:new()
		nSecond.localizedDescription = { nUtil.ToGUID("0x00000003"), nUtil.ToGUID("0x00000004") }
		nModifier.RegisterModifier("Second", nSecond)
	)"));

	const auto* text = texts.Find(utils::hash_id("Second"));
	REQUIRE(text);
	CHECK(text->name == 1);
	CHECK(text->description == 3);
}

TEST_CASE("a script that fails or has no texts harms nothing") {
	AbilityTexts texts;
	CHECK_FALSE(texts.Read("this is no script"));
	CHECK_FALSE(texts.Read("nothing = nil + 1"));
	CHECK(texts.Read("nPlain = nTemplate:new() nAbility.RegisterAbility(\"Plain\", nPlain)"));
	CHECK(texts.Find(utils::hash_id("Plain")) == nullptr);
}

TEST_CASE("an ability that names no table has its text in the shared one") {
	AbilityTexts texts;
	CHECK(texts.Read("nMeteor = Class.newClass() nMeteor.localizedName = nUtil.ToGUID(\"0x09c202bd\") nAbility.RegisterAbility(\"PlasmaRandom\", nMeteor)"));
	const auto* text = texts.Find(utils::hash_id("PlasmaRandom"));
	REQUIRE(text);
	CHECK(text->table == 0x46a91a19);
	CHECK(text->name == 0x09c202bd);
}

TEST_CASE("a script that makes its table only if there is none yet makes one") {
	AbilityTexts texts;
	CHECK(texts.Read(R"(
		if nModifier_Orion == nil then nModifier_Orion = Class.newClass() end
		nModifier_Orion.localizedName = nUtil.ToGUID("0x0a2f0368")
		nModifier.RegisterModifier("Orion", nModifier_Orion)
	)"));
	CHECK(texts.Find(utils::hash_id("Orion")) != nullptr);
}
