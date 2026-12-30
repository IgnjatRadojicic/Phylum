// Include
#include <doctest/doctest.h>

#include "game/abilityscripts.h"
#include "utils/functions.h"

#include <initializer_list>
#include <string>

using Game::AbilityScripts;

TEST_CASE("a script says where an ability's texts are, whatever else it asks the game for") {
	AbilityScripts texts;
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
	AbilityScripts texts;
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
	AbilityScripts texts;
	CHECK_FALSE(texts.Read("this is no script"));
	CHECK_FALSE(texts.Read("nothing = nil + 1"));
	CHECK(texts.Read("nPlain = nTemplate:new() nAbility.RegisterAbility(\"Plain\", nPlain)"));
	CHECK(texts.Find(utils::hash_id("Plain")) == nullptr);
}

TEST_CASE("an ability that names no table has its text in the shared one") {
	AbilityScripts texts;
	CHECK(texts.Read("nMeteor = Class.newClass() nMeteor.localizedName = nUtil.ToGUID(\"0x09c202bd\") nAbility.RegisterAbility(\"PlasmaRandom\", nMeteor)"));
	const auto* text = texts.Find(utils::hash_id("PlasmaRandom"));
	REQUIRE(text);
	CHECK(text->table == 0x46a91a19);
	CHECK(text->name == 0x09c202bd);
}

TEST_CASE("a script that makes its table only if there is none yet makes one") {
	AbilityScripts texts;
	CHECK(texts.Read(R"(
		if nModifier_Orion == nil then nModifier_Orion = Class.newClass() end
		nModifier_Orion.localizedName = nUtil.ToGUID("0x0a2f0368")
		nModifier.RegisterModifier("Orion", nModifier_Orion)
	)"));
	CHECK(texts.Find(utils::hash_id("Orion")) != nullptr);
}

TEST_CASE("a script gives the numbers of its description, by itself or from its damage") {
	AbilityScripts scripts;
	CHECK(scripts.Read(R"(
		nAbility_Strike = nAbility_Melee_Template:new()
		nAbility_Strike.damage = { { 12, 18 }, { 20, 30 } }
		nAbility_Strike.damageCoefficient = 0.05
		nAbility_Strike.primaryAttributeStat = nAbilityPrimaryStat.Damage
		nAbility_Strike.TranslateToken = function(token, rank, agent)
			if token == "duration" then return GetRankedValueHelper({ 3, 4 }, rank) end
			if token == "minWeapon" then return nClient.GetWeaponDamage("Strike")[1] end
			if token == "pet" then return nAttribute.GetAttributeValue(nClient.GetMyPlayerObjectId(), nAttributeType.PetDamage) end
			if token == "words" then return "none" end
		end
		nAbility.RegisterAbility("Strike", nAbility_Strike)
	)"));

	const auto strike = utils::hash_id("Strike");
	const AbilityScripts::Hero hero { .weaponMin = 4, .weaponMax = 9, .attribute = [](const std::string& name) { return name == "PetDamage" ? 7.f : 0.f; } };
	CHECK(scripts.GetNumber(strike, "minDamage", hero) == 12.f);
	CHECK(scripts.GetNumber(strike, "maxDamage", hero) == 18.f);
	CHECK(scripts.GetNumber(strike, "duration", hero) == 3.f);
	CHECK(scripts.GetNumber(strike, "minWeapon", hero) == 4.f);
	CHECK(scripts.GetNumber(strike, "pet", hero) == 7.f);
	for (const auto token : { "words", "radius", "other" }) {
		CAPTURE(token);
		CHECK_FALSE(scripts.GetNumber(strike, token, hero).has_value());
	}
	CHECK_FALSE(scripts.GetNumber(utils::hash_id("Other"), "minDamage", hero).has_value());

	const auto traits = scripts.GetTraits(strike);
	CHECK(traits.damageCoefficient == doctest::Approx(0.05f));
	CHECK(traits.healingCoefficient == 0.f);
	CHECK(traits.shownAs == "Damage");
	CHECK(traits.scalingAttribute.empty());
	CHECK(traits.shownFrom.empty());
}
