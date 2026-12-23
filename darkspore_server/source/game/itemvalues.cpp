
// Include
#include "itemvalues.h"

#include <iterator>
#include <string_view>

// Game
namespace {
	using enum Game::AttributeType;

	// The files' names, each checked against its place in the game's own data. Where two tags have one name,
	// the second is the percent one. Names that no item uses are left out.
	struct ValueName {
		std::string_view tag;
		Game::AttributeType attribute;
		int occurrence = 0;
	};

	constexpr ValueName valueNames[] {
		{ "strength", Strength }, { "dexterity", Dexterity }, { "mind", Mind }, { "health", MaxHealth }, { "mana", MaxMana },
		{ "critical", CriticalRating }, { "criticalDamage", CriticalDamageIncrease },
		{ "physicalDefense", PhysicalDefense }, { "energyDefense", EnergyDefense },
		{ "projectileSpeed", ProjectileSpeedIncrease }, { "cooldown", CooldownScale }, { "attackSpeed", AttackSpeedScale },
		{ "movementSpeed", MovementSpeedBuff }, { "aoeDamage", AoEDamage }, { "aoeResistance", AoEResistance }, { "aoeRadius", AoeRadius },
		{ "lifeSteal", LifeSteal }, { "manaSteal", ManaSteal },
		{ "damageTechType", TechnologyTypeDamage }, { "damageQuantumType", SpacetimeTypeDamage }, { "damageLifeType", LifeTypeDamage },
		{ "damagePlasmaType", ElementsTypeDamage }, { "damageNecroType", SupernaturalTypeDamage },
		{ "resistTechType", TechnologyTypeResistance }, { "resistQuantumType", SpacetimeTypeResistance }, { "resistLifeType", LifeTypeResistance },
		{ "resistPlasmaType", ElementsTypeResistance }, { "resistNecroType", SupernaturalTypeResistance },
		{ "petDamage", PetDamage }, { "petHealth", PetHealth },
		{ "crystalFind", CrystalFind }, { "dnaDropped", DNADropped }, { "lootFind", LootFind }, { "xpBoost", XPBoost },
		{ "rangeIncrease", RangeIncrease }, { "orbEffect", OrbEffectiveness }, { "surefooted", Surefooted },
		{ "overdriveBuildup", OverdriveBuildup }, { "overdriveDuration", OverdriveDuration },
		{ "buffDuration", BuffDuration }, { "debuffLengthen", DebuffDurationIncrease }, { "aoeDurInc", AoEDurationIncrease },
		{ "dotDamage", DoTDamageDoneIncrease }, { "physDmg", PhysicalDamageDoneIncrease }, { "energyDmg", EnergyDamageDoneIncrease },
		{ "aggroInc", AggroIncrease }, { "healInc", HealIncrease }, { "channelTime", ChannelTimeDecrease }, { "ccDur", CrowdControlDurationDecrease },
		{ "immStun", ImmuneToStunned }, { "immKnockBack", ImmuneToKnockback }, { "immSleep", ImmuneToSleep }, { "immTaunt", ImmuneToTaunted },
		{ "immTerror", ImmuneToTerrified }, { "immSilence", ImmuneToSilence }, { "immCurse", ImmuneToCursed }, { "immPoison", ImmuneToPoisonOrDisease },
		{ "immBurn", ImmuneToBurning }, { "immRoot", ImmuneToRooted }, { "immSlow", ImmuneToSlow }, { "immPull", ImmuneToPull },
		{ "deploy", DeployBonusInvincibilityTime },
		{ "minWpnDmg", MinWeaponDamage }, { "maxWpnDmg", MaxWeaponDamage },
		{ "minWpnDmg", MinWeaponDamagePercent, 1 }, { "maxWpnDmg", MaxWeaponDamagePercent, 1 }
	};
}

namespace Game {
	AttributeValues ReadItemValues(const pugi::xml_node& node) {
		AttributeValues values {};
		for (const auto& [tag, attribute, occurrence] : valueNames) {
			const auto tags = node.children(tag.data());
			if (std::distance(tags.begin(), tags.end()) > occurrence) {
				values[static_cast<size_t>(attribute)] = std::next(tags.begin(), occurrence)->text().as_float();
			}
		}
		return values;
	}
}
