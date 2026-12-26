
// Include
#include "itemstattext.h"

#include <cmath>
#include <format>
#include <string_view>
#include <utility>

// Game
namespace {
	using Game::AttributeType;

	// creatureprofile.html in Data/Web.package
	constexpr std::array<std::pair<AttributeType, std::string_view>, 71> keys {{
		{ AttributeType::Strength, "STR" }, { AttributeType::Dexterity, "DEX" }, { AttributeType::Mind, "MIND" },
		{ AttributeType::MaxHealth, "HLTH" }, { AttributeType::MaxMana, "MANA" }, { AttributeType::PhysicalDefense, "PDEF" },
		{ AttributeType::EnergyDefense, "EDEF" }, { AttributeType::CriticalRating, "CRTR" },
		{ AttributeType::CriticalDamageIncrease, "CRTD" }, { AttributeType::ProjectileSpeedIncrease, "PROS" },
		{ AttributeType::CooldownScale, "COOL" }, { AttributeType::AoEDamage, "AOEDMG" }, { AttributeType::AoEResistance, "AOERES" },
		{ AttributeType::MovementSpeedBuff, "MOV" }, { AttributeType::LifeSteal, "LFSTL" }, { AttributeType::ManaSteal, "MNSTL" },
		{ AttributeType::AttackSpeedScale, "ATTSP" }, { AttributeType::AoeRadius, "AOERAD" }, { AttributeType::PetDamage, "PETD" },
		{ AttributeType::PetHealth, "PETH" }, { AttributeType::CrystalFind, "CRYS" }, { AttributeType::DNADropped, "DNA" },
		{ AttributeType::OrbEffectiveness, "ORB" }, { AttributeType::RangeIncrease, "RANGE" },
		{ AttributeType::OverdriveDuration, "ODDUR" }, { AttributeType::OverdriveBuildup, "ODBLD" },
		{ AttributeType::LifeTypeDamage, "LFDMG" }, { AttributeType::TechnologyTypeDamage, "TCHDMG" },
		{ AttributeType::SpacetimeTypeDamage, "QNTDMG" }, { AttributeType::SupernaturalTypeDamage, "NCRDMG" },
		{ AttributeType::ElementsTypeDamage, "PLSDMG" }, { AttributeType::LifeTypeResistance, "LFRES" },
		{ AttributeType::TechnologyTypeResistance, "TCHRES" }, { AttributeType::SpacetimeTypeResistance, "QNTRES" },
		{ AttributeType::SupernaturalTypeResistance, "NCRRES" }, { AttributeType::ElementsTypeResistance, "PLSRES" },
		{ AttributeType::LootFind, "LOOT" }, { AttributeType::Surefooted, "SURE" }, { AttributeType::BuffDuration, "BUFD" },
		{ AttributeType::DebuffDuration, "DBUFD" }, { AttributeType::DebuffDurationIncrease, "DBUFI" },
		{ AttributeType::ImmuneToStunned, "ISTUN" }, { AttributeType::ImmuneToBanish, "IBANISH" },
		{ AttributeType::ImmuneToKnockback, "IKNCKB" }, { AttributeType::ImmuneToShocked, "ISHOCK" },
		{ AttributeType::ImmuneToSleep, "ISLEEP" }, { AttributeType::ImmuneToTaunted, "ITAUNT" },
		{ AttributeType::ImmuneToTerrified, "ITERROR" }, { AttributeType::ImmuneToSilence, "ISLNCE" },
		{ AttributeType::ImmuneToCursed, "ICURSE" }, { AttributeType::ImmuneToPoisonOrDisease, "IPOIS" },
		{ AttributeType::ImmuneToBurning, "IBURN" }, { AttributeType::ImmuneToRooted, "IROOT" }, { AttributeType::ImmuneToSlow, "ISLOW" },
		{ AttributeType::ImmuneToPull, "IPULL" }, { AttributeType::DoTDamageDoneIncrease, "DOTDMG" },
		{ AttributeType::AggroIncrease, "AGGROI" }, { AttributeType::AggroDecrease, "AGGROD" },
		{ AttributeType::PhysicalDamageDoneIncrease, "PYDMG" }, { AttributeType::PhysicalDamageDoneByAbilityIncrease, "PYADMG" },
		{ AttributeType::EnergyDamageDoneIncrease, "EYDMG" }, { AttributeType::EnergyDamageDoneByAbilityIncrease, "EYADMG" },
		{ AttributeType::ChannelTimeDecrease, "CHAN" }, { AttributeType::CrowdControlDurationDecrease, "CCD" },
		{ AttributeType::DoTDurationDecrease, "DOTDUR" }, { AttributeType::AoEDurationIncrease, "AOEDUR" },
		{ AttributeType::HealIncrease, "HEAL" }, { AttributeType::PhysicalDamageDecreaseFlat, "PYFLAT" },
		{ AttributeType::EnergyDamageDecreaseFlat, "EYFLAT" }, { AttributeType::MinWeaponDamage, "MINWD" },
		{ AttributeType::MaxWeaponDamage, "MAXWD" }
	}};
}

namespace Game {
	std::string ItemStatText(const AttributeValues& values) {
		std::string text;
		for (const auto& [attribute, key] : keys) {
			const auto value = values[static_cast<size_t>(attribute)] * (ItemStats::IsShare(attribute) ? 100.f : 1.f);
			if (const auto shown = std::lround(value); shown != 0) {
				text += std::format("{},{},0;", key, shown);
			}
		}
		return text;
	}
}
