
// Include
#include "abilityitems.h"

#include <algorithm>
#include <initializer_list>
#include <utility>

// Game
namespace {
	using Game::AttributeType;
	using Game::ItemPiece;

	ItemPiece Suffix(uint16_t id, uint32_t minLevel, std::string heroClass, std::string science, std::initializer_list<std::pair<AttributeType, float>> shares) {
		ItemPiece piece { .id = id, .minLevel = minLevel, .maxLevel = 1000, .isUnique = true, .partTypes = { "offense" },
			.scienceTypes = { std::move(science) } };
		if (!heroClass.empty()) {
			piece.classTypes.push_back(std::move(heroClass));
		}
		for (const auto& [attribute, share] : shares) {
			piece.values[static_cast<size_t>(attribute)] = share;
		}
		return piece;
	}
}

namespace Game {
	void AbilityItems::Add(std::vector<ItemPiece>& suffixes, bool drop) {
		using enum AttributeType;
		constexpr uint32_t neverDrops = 999; // As EA keeps an item from dropping

		std::vector<ItemPiece> added {
			// Jinx: "Nashak's" and "Vakra's"
			Suffix(10246, 31, "tempest", "necro", { { Mind, 30.f }, { MaxHealth, 30.f }, { AttackSpeedScale, 20.f } }),
			Suffix(10247, 41, "tempest", "necro", { { Mind, 40.f }, { AoEDamage, 15.f }, { AoeRadius, 10.f } }),
			// Seraph-XS: "Inoton's" and "Zaeto's"
			Suffix(10248, 31, "ravager", "cyber", { { Dexterity, 20.f }, { CriticalDamageIncrease, 40.f }, { TechnologyTypeDamage, 10.f } }),
			Suffix(10249, 41, "ravager", "cyber", { { Dexterity, 30.f }, { AttackSpeedScale, 20.f } }),
			// Vex: "Prenara's" and "Ilumina's"
			Suffix(10250, 31, "ravager", "chrono", { { Strength, 10.f }, { MaxHealth, 40.f }, { AttackSpeedScale, 25.f } }),
			Suffix(10251, 41, "ravager", "chrono", { { Strength, 20.f }, { CriticalRating, 30.f }, { SpacetimeTypeDamage, 10.f }, { ImmuneToRooted, 10.f } }),
			// Arborus: "Gunta's" and "Sukoba's"
			Suffix(10252, 31, "sentinel", "bio", { { Strength, 20.f }, { AttackSpeedScale, 25.f }, { OverdriveBuildup, 30.f } }),
			Suffix(10253, 41, "sentinel", "bio", { { Strength, 15.f }, { CriticalDamageIncrease, 50.f }, { LifeSteal, 6.f } }),
			// Zrin: "Zerak's" and "Sikar's"
			Suffix(10254, 21, "sentinel", "plasma", { { Strength, 30.f }, { CooldownScale, 10.f }, { PetHealth, 80.f } }),
			Suffix(10255, 41, "sentinel", "plasma", { { Strength, 25.f }, { MaxMana, 30.f }, { AoEDamage, 20.f }, { ImmuneToBurning, 10.f } }),
			// Lumin: "Amalek's" and "Daneon's", for every class as EA has them
			Suffix(10256, 31, "", "plasma", { { Dexterity, 30.f }, { AoEDamage, 20.f }, { ManaSteal, 5.f } }),
			Suffix(10257, 41, "", "plasma", { { Dexterity, 20.f }, { MaxMana, 35.f }, { AoeRadius, 17.f } }),
			// Savage: "Oklob's" and "Prinnia's"
			Suffix(10258, 31, "sentinel", "bio", { { Strength, 10.f }, { MaxHealth, 20.f }, { AttackSpeedScale, 20.f }, { PetHealth, 60.f } }),
			Suffix(10259, 41, "sentinel", "bio", { { Dexterity, 20.f }, { PetDamage, 40.f }, { BuffDuration, 60.f } }),
			// Goliath: "Voltari's" and "Mjolnir's"
			Suffix(10260, 21, "sentinel", "cyber", { { Strength, 30.f }, { MaxMana, 30.f }, { EnergyDefense, 20.f }, { TechnologyTypeDamage, 7.f } }),
			Suffix(10261, 41, "sentinel", "cyber", { { Strength, 40.f }, { CooldownScale, 14.f }, { OverdriveBuildup, 25.f } }),
			// Skar: "Hajish's" and "Skrae's"
			Suffix(10262, 31, "ravager", "necro", { { Dexterity, 30.f }, { LifeSteal, 4.f }, { AttackSpeedScale, 15.f } }),
			Suffix(10263, 41, "ravager", "necro", { { Dexterity, 20.f }, { CriticalRating, 20.f }, { CriticalDamageIncrease, 50.f } }),
			// Char: "Rygia's" and "Tinder's"
			Suffix(10264, 31, "tempest", "plasma", { { Mind, 40.f }, { PhysicalDefense, 20.f }, { ElementsTypeDamage, 7.f } }),
			Suffix(10265, 41, "tempest", "plasma", { { Mind, 25.f }, { MaxHealth, 25.f }, { DoTDamageDoneIncrease, 20.f }, { ImmuneToBurning, 10.f } }),
			// Arakna: "Chagash's" and "Zejar's"
			Suffix(10266, 21, "ravager", "necro", { { Dexterity, 30.f }, { CriticalRating, 30.f }, { CooldownScale, 15.f } }),
			Suffix(10267, 41, "ravager", "necro", { { Dexterity, 20.f }, { MaxHealth, 25.f }, { CriticalDamageIncrease, 20.f }, { ManaSteal, 4.f } }),
			// Orion: "Gantar's" and "Tachyon's"
			Suffix(10268, 41, "tempest", "chrono", { { Mind, 30.f }, { MaxHealth, 30.f }, { CooldownScale, 10.f }, { ImmuneToBurning, 10.f } }),
			Suffix(10269, 41, "tempest", "chrono", { { Mind, 30.f }, { AoEDamage, 35.f }, { AttackSpeedScale, 20.f } }),
			// Maldri: "Zelem's" and "Nexun's"
			Suffix(10270, 31, "ravager", "chrono", { { Dexterity, 30.f }, { MaxMana, 30.f }, { PhysicalDefense, 30.f } }),
			Suffix(10271, 41, "ravager", "chrono", { { Dexterity, 20.f }, { CriticalRating, 35.f }, { CriticalDamageIncrease, 35.f } }),
			// Tork: "Torkun's" and "Dilke's"
			Suffix(10272, 41, "tempest", "bio", { { Mind, 20.f }, { MaxHealth, 40.f }, { MaxMana, 30.f } }),
			Suffix(10273, 51, "tempest", "bio", { { Mind, 40.f }, { MaxMana, 25.f }, { AoEDurationIncrease, 25.f } }),
			// Meditron: "Surjon's" and "Ardale's"
			Suffix(10274, 21, "tempest", "cyber", { { Mind, 30.f }, { CooldownScale, 15.f }, { ChannelTimeDecrease, 18.f } }),
			Suffix(10275, 31, "tempest", "cyber", { { Mind, 50.f }, { MaxHealth, 25.f }, { MaxMana, 25.f } })
		};
		for (auto& suffix : added) {
			if (!drop) {
				suffix.minLevel = neverDrops;
			}
			const auto place = std::ranges::lower_bound(suffixes, suffix.id, {}, &ItemPiece::id);
			if (place == suffixes.end() || place->id != suffix.id) {
				suffixes.insert(place, std::move(suffix));
			}
		}
	}
}
