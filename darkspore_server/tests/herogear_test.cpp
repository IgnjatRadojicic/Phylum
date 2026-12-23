
// Include
#include <doctest/doctest.h>

#include "game/herogear.h"
#include "game/itemvalues.h"
#include "utils/functions.h"

#include <vector>

using namespace Game;

TEST_CASE("A hero gets what all six items give, and nothing for a seventh") {
	const std::vector<MeasuredItem> items(7, { .slot = ItemSlot::Defense, .level = 5 });
	CHECK(HeroGear(items).GetValue(AttributeType::MaxHealth) == 6 * 47.f);
}

TEST_CASE("Gear at most doubles a hero's speed") {
	const std::vector<MeasuredItem> boots(2, { .slot = ItemSlot::Foot, .level = 300 });
	CHECK(HeroGear(boots).GetValue(AttributeType::MovementSpeedBuff) == 1.f);
}

TEST_CASE("The weapon worn scales its hero's damage") {
	CHECK(HeroGear().GetWeaponDamage(6.f, 12.f) == std::pair(6.f, 12.f));

	const std::vector<MeasuredItem> weapon { { .slot = ItemSlot::Weapon, .level = 20 } };
	// 0.58824 * 1.05^10 * 1.04^10 = 1.418.
	CHECK(HeroGear(weapon).GetWeaponDamage(6.f, 12.f) == std::pair(8.f, 17.f));
}

TEST_CASE("The ship's stat upgrades raise the limits") {
	CHECK(HeroGear::LimitScale(0) == 1.f);
	CHECK(HeroGear::LimitScale(18) == 250.f);
	CHECK(HeroGear::LimitScale(19) == 1.f);
}

TEST_CASE("An improvement's file names what it raises, the percent one second") {
	pugi::xml_document document;
	document.load_string("<lootsuffix><strength>40.0</strength><minWpnDmg>3.0</minWpnDmg><minWpnDmg>12.0</minWpnDmg><unknown>5</unknown></lootsuffix>");
	const auto values = ReadItemValues(document.first_child());
	CHECK(values[static_cast<size_t>(AttributeType::Strength)] == 40.f);
	CHECK(values[static_cast<size_t>(AttributeType::MinWeaponDamage)] == 3.f);
	CHECK(values[static_cast<size_t>(AttributeType::MinWeaponDamagePercent)] == 12.f);
	CHECK(values[static_cast<size_t>(AttributeType::Mind)] == 0.f);
}

TEST_CASE("A unique item raises its hero's squad ability, the best one counts") {
	const auto terrify = utils::hash_id("Terrify");
	const std::vector<MeasuredItem> items { { .power = FindItemPower(10218) }, { .power = FindItemPower(10217) } };
	CHECK(HeroGear(items).GetAbilityRank(terrify) == 7);
	CHECK(HeroGear(items).GetAbilityRank(utils::hash_id("Ghostform")) == 1);
	CHECK(HeroGear().GetAbilityRank(terrify) == 1);
	CHECK(HeroGear(items).GetModifiers().empty());
}

TEST_CASE("A unique item keeps its modifier on the hero") {
	const std::vector<MeasuredItem> items { { .power = FindItemPower(10205) }, { .power = FindItemPower(1) } };
	CHECK(HeroGear(items).GetModifiers() == std::vector { utils::hash_id("Loot_ManaShield") });
	CHECK(HeroGear(items).GetAbilityRank(0) == 1);
}
