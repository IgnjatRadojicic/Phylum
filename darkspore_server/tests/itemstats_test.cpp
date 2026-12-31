
// Include
#include <doctest/doctest.h>

#include "game/itemstats.h"

#include <cmath>

using namespace Game;
using SporeNet::PartRarity;

namespace {
	float Value(const AttributeValues& values, AttributeType type) {
		return values[static_cast<size_t>(type)];
	}

	AttributeValues Only(AttributeType type, float value) {
		AttributeValues values {};
		values[static_cast<size_t>(type)] = value;
		return values;
	}
}

TEST_CASE("Things grow by five percent a level, and slower from level 10 on") {
	CHECK(ItemStats::LevelScale(0) == 1.f);
	CHECK(ItemStats::LevelScale(1) == doctest::Approx(1.05f));
	CHECK(ItemStats::LevelScale(11) == doctest::Approx(std::pow(1.05f, 10.f) * 1.04f));
}

TEST_CASE("A plain item gives what its slot gives") {
	// 75 of a hundred for 50 points at level 5: 47.86.
	const auto defense = ItemStats::Of({ .slot = ItemSlot::Defense, .level = 5 });
	CHECK(Value(defense, AttributeType::MaxHealth) == 47.f);

	const auto foot = ItemStats::Of({ .slot = ItemSlot::Foot, .level = 20 });
	CHECK(Value(foot, AttributeType::MovementSpeedBuff) == doctest::Approx(0.05f));
	CHECK(Value(foot, AttributeType::PhysicalDefense) > 0.f);
}

TEST_CASE("An improvement buys stats with the item's points") {
	const auto strength = Only(AttributeType::Strength, 100.f);
	// One raised stat makes 50 points 60, and strength costs ten each: 6 * 1.276.
	const auto item = ItemStats::Of({ .slot = ItemSlot::Offense, .level = 5, .suffix = &strength });
	CHECK(Value(item, AttributeType::Strength) == 7.f);

	// A rare item puts 60 percent of its points in the suffix.
	const auto rare = ItemStats::Of({ .slot = ItemSlot::Offense, .level = 5, .rarity = PartRarity::Rare, .suffix = &strength });
	CHECK(Value(rare, AttributeType::Strength) == 4.f);
	const auto rareUnique = ItemStats::Of({ .slot = ItemSlot::Offense, .level = 5, .rarity = PartRarity::RareUnique, .suffix = &strength });
	CHECK(rareUnique == rare);
}

TEST_CASE("The numbers are those of the client's tooltip") {
	// Suffix 10158, level 13, shown as an epic: +16 Health, +19 Power, +16 Dodge Rating, +16 Resist Rating.
	AttributeValues values {};
	for (const auto type : { AttributeType::MaxHealth, AttributeType::MaxMana, AttributeType::PhysicalDefense, AttributeType::EnergyDefense }) {
		values[static_cast<size_t>(type)] = 25.f;
	}
	const auto item = ItemStats::Of({ .slot = ItemSlot::Utility, .level = 13, .rarity = PartRarity::Epic, .suffix = &values });
	CHECK(Value(item, AttributeType::MaxHealth) == 16.f);
	CHECK(Value(item, AttributeType::MaxMana) == 19.f);
	CHECK(Value(item, AttributeType::PhysicalDefense) == 16.f);
	CHECK(Value(item, AttributeType::EnergyDefense) == 16.f);
}

TEST_CASE("Other improvements count as they are, percents as fractions") {
	const auto cooldown = Only(AttributeType::CooldownScale, 8.f);
	const auto item = ItemStats::Of({ .slot = ItemSlot::Utility, .level = 40, .suffix = &cooldown });
	CHECK(Value(item, AttributeType::CooldownScale) == doctest::Approx(0.08f));
}

TEST_CASE("Each percent is a fraction, and what is no percent stays") {
	for (const auto percent : { AttributeType::CriticalDamageIncrease, AttributeType::AoEDamage, AttributeType::BuffDuration, AttributeType::PetHealth, AttributeType::Surefooted,
		AttributeType::DoTDamageDoneIncrease, AttributeType::AggroIncrease, AttributeType::ChannelTimeDecrease, AttributeType::HealIncrease,
		AttributeType::MinWeaponDamagePercent, AttributeType::MaxWeaponDamagePercent, AttributeType::XPBoost }) {
		const auto values = Only(percent, 20.f);
		CHECK(Value(ItemStats::Of({ .slot = ItemSlot::Utility, .level = 40, .suffix = &values }), percent) == doctest::Approx(0.2f));
	}
	for (const auto plain : { AttributeType::ImmuneToStunned, AttributeType::ImmuneToPull, AttributeType::DeployBonusInvincibilityTime }) {
		const auto values = Only(plain, 20.f);
		CHECK(Value(ItemStats::Of({ .slot = ItemSlot::Utility, .level = 40, .suffix = &values }), plain) == 20.f);
	}
}

TEST_CASE("An item whose improvements raise nothing gives nothing at all") {
	const AttributeValues none {};
	CHECK(ItemStats::Of({ .slot = ItemSlot::Defense, .level = 5, .suffix = &none }) == none);
}

TEST_CASE("The weapon of a hero without hands gives what hands would, from 5-1 on") {
	const auto early = ItemStats::Of({ .slot = ItemSlot::Weapon, .level = 20, .rarity = PartRarity::Uncommon, .replacesHands = true });
	CHECK(Value(early, AttributeType::ProjectileSpeedIncrease) == 0.f);
	const auto late = ItemStats::Of({ .slot = ItemSlot::Weapon, .level = 50, .rarity = PartRarity::Uncommon, .replacesHands = true });
	CHECK(Value(late, AttributeType::ProjectileSpeedIncrease) == doctest::Approx(0.125f));
}

TEST_CASE("A hero's level is that of their items") {
	CHECK(ItemStats::GearScore({}) == 0.f);
	CHECK(ItemStats::GearScore({ 5, 5, 5, 5, 5, 5 }) == 5.f);
	CHECK(ItemStats::GearScore({ 100, 100, 100, 100, 100, 100 }) == 100.f);
	// One item of six lifts it a little.
	CHECK(ItemStats::GearScore({ 5, 0, 0, 0, 0, 0 }) == 1.f);
}
