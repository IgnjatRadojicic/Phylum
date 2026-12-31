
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
