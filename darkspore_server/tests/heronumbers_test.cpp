// Include
#include <doctest/doctest.h>

#include "game/heronumbers.h"
#include "utils/functions.h"

#include <array>
#include <ostream>
#include <string>

using Game::AbilityScripts;
using Game::HeroBase;
using Game::HeroNumbers;

namespace {
	// As the game shows him without items: 270 health, 113 power, 192 critical, 128 resist and 288 dodge rating
	const HeroBase blitz {
		.strength = 14, .dexterity = 23, .mind = 13, .health = 200, .mana = 100, .physicalDefense = 150, .energyDefense = 50, .critical = 100,
		.weaponMin = 4, .weaponMax = 12, .mainStat = "Dexterity"
	};

	bool Has(const std::string& text, const std::string& part) {
		return text.find(part) != std::string::npos;
	}
}

TEST_CASE("a hero's stats are what the class gives and what the main stats add") {
	const AbilityScripts scripts;
	CHECK(HeroNumbers(blitz, scripts).GetStats() ==
		"STR,14,0;DEX,23,0;MIND,13,0;HLTH,200,70;MANA,100,13;PDEF,150,138;EDEF,50,78;CRTR,100,92;");
}

TEST_CASE("damage and healing grow with the hero, and what is no such number stays") {
	AbilityScripts scripts;
	CHECK(scripts.Read(R"(
		nAbility_Ride = Class.newClass()
		nAbility_Ride.damage = { { 12, 18 } }
		nAbility_Ride.damageCoefficient = 0.05
		nAbility_Ride.healingCoefficient = 0.1
		nAbility_Ride.TranslateToken = function(token)
			return ({ duration = 2.5, percent = 50, healing = 10, minSecondaryDamage = 14, minBonusDamage = 2 })[token]
		end
		nAbility.RegisterAbility("Ride", nAbility_Ride)
	)"));
	const std::array abilities { 1u, utils::hash_id("Ride") };
	const auto values = HeroNumbers(blitz, scripts).GetValues(abilities);
	const auto ride = std::to_string(abilities[1]);

	CHECK(Has(values, ride + "!minDamage,21;")); // 12 * (1 + (23 - 8) * 0.05), as the game shows it
	CHECK(Has(values, ride + "!maxDamage,32;")); // 31.5, rounded up
	CHECK(Has(values, ride + "!minSecondaryDamage,24;")); // 24.5: a half goes to the even number
	CHECK(Has(values, ride + "!minBonusDamage,4;"));      // 3.5
	CHECK(Has(values, ride + "!healing,25;"));
	CHECK(Has(values, ride + "!duration,2.5;"));
	CHECK(Has(values, ride + "!percent,50;"));
	CHECK(values.find("!minDamage") < values.find("!maxDamage"));
	CHECK(Has(values, "1!0,0;")); // The page stops at one without any
}

TEST_CASE("a basic attack does no less than the hero's weapon") {
	AbilityScripts scripts;
	CHECK(scripts.Read(R"(
		nAbility_Slash = Class.newClass()
		nAbility_Slash.damage = { { 1, 2 } }
		nAbility.RegisterAbility("Slash", nAbility_Slash)
	)"));
	const auto slash = utils::hash_id("Slash");
	const auto name = std::to_string(slash);
	const std::array first { slash, 1u };
	const std::array second { 1u, slash };
	CHECK(Has(HeroNumbers(blitz, scripts).GetValues(first), name + "!minDamage,4;" + name + "!maxDamage,12;"));
	CHECK(Has(HeroNumbers(blitz, scripts).GetValues(second), name + "!minDamage,1;" + name + "!maxDamage,2;"));
}

TEST_CASE("beside an ability's name stands the number its script chooses, which can be another ability's") {
	AbilityScripts scripts;
	CHECK(scripts.Read(R"(
		local function make(name, stat, source)
			local script = Class.newClass()
			script.primaryAttributeStat = stat
			script.primaryAttributeStatDelegate = source and nUtil.SPID(source)
			nAbility.RegisterAbility(name, script)
		end
		make("Plain")
		make("Ghostform", nAbilityPrimaryStat.Duration)
		make("StormField", nAbilityPrimaryStat.Damage)
		make("Storm", nAbilityPrimaryStat.Damage, "StormField")
		make("Odd", "Unheard")
		nAbility_Vines = Class.newClass()
		nAbility_Vines.PrimaryAttributeStat = nAbilityPrimaryStat.SingleDamage
		nAbility_Vines.PrimaryAttributeStatDelegate = nUtil.SPID("StormField")
		nAbility.RegisterAbility("Vines", nAbility_Vines)
	)"));
	const auto shown = [&](const char* name) {
		const std::array ability { utils::hash_id(name) };
		const auto text = HeroNumbers(blitz, scripts).GetShown(ability);
		return text.substr(text.find('!') + 1);
	};
	CHECK(shown("Plain") == "DMG!minDamage,maxDamage;");
	CHECK(shown("Ghostform") == "SECONDS!duration;");
	CHECK(shown("Storm") == "DMG!StormField.minDamage,StormField.maxDamage;");
	CHECK(shown("Odd") == "0!0;");
	CHECK(shown("Vines") == "DMG!StormField.minDamage,StormField.maxDamage;"); // In capitals, as Virulent Vines; the other one says how
}
