
// Include
#include "catalyst.h"

#include "utils/functions.h"

#include "raknet/types.h"

#include <algorithm>
#include <cctype>
#include <utility>

// Game
namespace Game {
	std::string to_string(CatalystColor color) {
		switch (color) {
			case CatalystColor::Blue: return "blue";
			case CatalystColor::Prismatic: return "prismatic";
			case CatalystColor::Gold: return "yellow";
			case CatalystColor::Red: return "red";
			case CatalystColor::Green: return "green";
		}
		return "unknown";
	}

	std::string to_string(CatalystRarity rarity) {
		switch (rarity) {
			case CatalystRarity::Common: return "common";
			case CatalystRarity::Rare: return "rare";
			case CatalystRarity::Epic: return "epic";
		}
		return "unknown";
	}

	std::string to_string(CatalystType type) {
		switch (type) {
			case CatalystType::AoEDamage: return "aoedamage";
			case CatalystType::AttackSpeed: return "attackspeed";
			case CatalystType::BuffDuration: return "buffduration";
			case CatalystType::CCReduction: return "ccreduction";
			case CatalystType::Cooldown: return "cooldown";
			case CatalystType::Crit: return "crit";
			case CatalystType::Damage: return "damage";
			case CatalystType::DamageAura: return "damageaura";
			case CatalystType::DebuffDuration: return "debuffduration";
			case CatalystType::DebuffIncrease: return "debuffincrease";
			case CatalystType::DefenseRating: return "defenserating";
			case CatalystType::DeflectionRating: return "deflectionrating";
			case CatalystType::Dexterity: return "dexterity";
			case CatalystType::DodgeRating: return "dodgerating";
			case CatalystType::Health: return "health";
			case CatalystType::ImmunePoison: return "immunepoison";
			case CatalystType::ImmuneSleep: return "immunesleep";
			case CatalystType::ImmuneSlow: return "immuneslow";
			case CatalystType::ImmuneStun: return "immunestun";
			case CatalystType::Knockback: return "knockback";
			case CatalystType::LifeLeech: return "lifeleech";
			case CatalystType::Mana: return "mana";
			case CatalystType::ManaCostReduction: return "manacostreduction";
			case CatalystType::ManaLeech: return "manaleech";
			case CatalystType::Mind: return "mind";
			case CatalystType::MoveSpeed: return "movespeed";
			case CatalystType::OrbEffectiveness: return "orbeffectiveness";
			case CatalystType::OverdriveBuildup: return "overdrivebuildup";
			case CatalystType::PetDamage: return "petdamage";
			case CatalystType::PetHealth: return "pethealth";
			case CatalystType::ProjectileSpeed: return "projectilespeed";
			case CatalystType::RangeIncrease: return "rangeincrease";
			case CatalystType::Strength: return "strength";
			case CatalystType::Surefooted: return "surefooted";
			case CatalystType::Thorns: return "thorns";
		}
		return "unknown";
	}

	// Catalyst
	Catalyst::Catalyst(std::string_view noun, uint16_t level) : mNounId(utils::hash_id(std::string(noun))), mRarity(CatalystRarity::Common), mLevel(level) {
		std::string name(noun.substr(0, noun.find('.')));
		std::ranges::transform(name, name.begin(), [](unsigned char letter) { return static_cast<char>(std::tolower(letter)); });
		const auto takeStart = [&name](std::string_view start) {
			const bool has = name.starts_with(start);
			name.erase(0, has ? start.size() : 0);
			return has;
		};
		const auto takeEnd = [&name](std::string_view end) {
			const bool has = name.ends_with(end);
			name.erase(name.size() - (has ? end.size() : 0));
			return has;
		};

		takeStart("crystal_");
		if (takeStart("wild_")) {
			mColor = CatalystColor::Prismatic;
		}
		if (takeEnd("_rare")) {
			mRarity = CatalystRarity::Rare;
		} else if (takeEnd("_epic")) {
			mRarity = CatalystRarity::Epic;
		}
		for (auto type = std::to_underlying(CatalystType::AoEDamage); type <= std::to_underlying(CatalystType::Thorns); ++type) {
			if (name == to_string(static_cast<CatalystType>(type))) {
				mType = static_cast<CatalystType>(type);
				break;
			}
		}

		if (mColor == CatalystColor::Prismatic) {
			return;
		}

		switch (mType) {
			case CatalystType::AoEDamage:
			case CatalystType::AttackSpeed:
			case CatalystType::Crit:
			case CatalystType::Damage:
			case CatalystType::DamageAura:
			case CatalystType::DebuffIncrease:
			case CatalystType::Knockback:
			case CatalystType::Mana:
			case CatalystType::ProjectileSpeed:
				mColor = CatalystColor::Red;
				break;

			case CatalystType::BuffDuration:
			case CatalystType::DebuffDuration:
			case CatalystType::Dexterity:
			case CatalystType::Mind:
			case CatalystType::PetDamage:
			case CatalystType::PetHealth:
			case CatalystType::Strength:
				mColor = CatalystColor::Gold;
				break;

			case CatalystType::CCReduction:
			case CatalystType::DefenseRating:
			case CatalystType::DeflectionRating:
			case CatalystType::DodgeRating:
			case CatalystType::Health:
			case CatalystType::ImmunePoison:
			case CatalystType::ImmuneSleep:
			case CatalystType::ImmuneSlow:
			case CatalystType::ImmuneStun:
			case CatalystType::ManaCostReduction:
			case CatalystType::Surefooted:
			case CatalystType::Thorns:
				mColor = CatalystColor::Blue;
				break;

			case CatalystType::Cooldown:
			case CatalystType::LifeLeech:
			case CatalystType::ManaLeech:
			case CatalystType::MoveSpeed:
			case CatalystType::OrbEffectiveness:
			case CatalystType::OverdriveBuildup:
			case CatalystType::RangeIncrease:
				mColor = CatalystColor::Green;
				break;
		}
	}

	uint32_t Catalyst::GetNounId() const {
		return mNounId;
	}

	CatalystType Catalyst::GetType() const {
		return mType;
	}

	CatalystColor Catalyst::GetColor() const {
		return mColor;
	}

	CatalystRarity Catalyst::GetRarity() const {
		return mRarity;
	}

	uint16_t Catalyst::GetLevel() const {
		return mLevel;
	}

	bool Catalyst::MatchingColor(const Catalyst& other) const {
		const auto color = GetColor();
		const auto otherColor = other.GetColor();
		if (color == CatalystColor::None || otherColor == CatalystColor::None) {
			return false;
		} else if (color == CatalystColor::Prismatic || otherColor == CatalystColor::Prismatic) {
			return true;
		}
		return color == otherColor;
	}

	void Catalyst::WriteTo(RakNet::BitStream& stream) const {
		Write<uint32_t>(stream, mNounId);
		Write<uint16_t>(stream, mLevel);

		// padding?
		Write<uint32_t>(stream, 0x00);
		Write<uint32_t>(stream, 0x00);
		Write<uint16_t>(stream, 0x00);
	}

	void Catalyst::WriteReflection(RakNet::BitStream& stream) const {
		RakNet::reflection_serializer<2> reflector(stream);
		reflector.begin();
		reflector.write<0>(mNounId);
		reflector.write<1>(mLevel);
		reflector.end();
	}
}
