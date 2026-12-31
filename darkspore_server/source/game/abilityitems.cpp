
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
			.scienceTypes = { std::move(science) }, .classTypes = { std::move(heroClass) } };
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
			// Arborus: "Gunta's" and "Sukoba's"
			Suffix(10252, 31, "sentinel", "bio", { { Strength, 20.f }, { AttackSpeedScale, 25.f }, { OverdriveBuildup, 30.f } }),
			Suffix(10253, 41, "sentinel", "bio", { { Strength, 15.f }, { CriticalDamageIncrease, 50.f }, { LifeSteal, 6.f } }),
			// Orion: "Gantar's" and "Tachyon's"
			Suffix(10268, 41, "tempest", "chrono", { { Mind, 30.f }, { MaxHealth, 30.f }, { CooldownScale, 10.f }, { ImmuneToBurning, 10.f } }),
			Suffix(10269, 41, "tempest", "chrono", { { Mind, 30.f }, { AoEDamage, 35.f }, { AttackSpeedScale, 20.f } }),
			// Maldri: "Zelem's" and "Nexun's"
			Suffix(10270, 31, "ravager", "chrono", { { Dexterity, 30.f }, { MaxMana, 30.f }, { PhysicalDefense, 30.f } }),
			Suffix(10271, 41, "ravager", "chrono", { { Dexterity, 20.f }, { CriticalRating, 35.f }, { CriticalDamageIncrease, 35.f } })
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
