
// Include
#include "cashoutrules.h"

#include <algorithm>

// Game
namespace Game {
	uint32_t CashOutRules::ItemCount(uint32_t planets) {
		return std::min(planets, mostItems);
	}

	uint32_t CashOutRules::ItemLevel(uint32_t levelIndex, uint32_t planets) {
		// majorLevelMultiplier, minorLevelMultiplier and lastMinorLevelBonus of LootPreferences.
		constexpr uint32_t perWorld = 10;
		constexpr uint32_t lastPlanetBonus = 6;
		if (levelIndex == 0 || planets == 0) {
			return 0;
		}
		const uint32_t planet = (levelIndex - 1) % planetsPerWorld + 1;
		const uint32_t level = World(levelIndex) * perWorld + planet;
		return level + (planet == planetsPerWorld ? lastPlanetBonus : std::min(planets, planetsPerWorld) - 1);
	}

	uint32_t CashOutRules::World(uint32_t levelIndex) {
		return levelIndex > 0 ? (levelIndex - 1) / planetsPerWorld + 1 : 0;
	}

	SporeNet::PartRarity CashOutRules::RarityOf(uint32_t roll, const CashOutOdds& odds) {
		// The highest rolls are the best.
		constexpr uint32_t highest = 100;
		if (roll + odds.epic > highest) {
			return SporeNet::PartRarity::EpicUnique;
		}
		return roll + odds.rare > highest ? SporeNet::PartRarity::RareUnique : SporeNet::PartRarity::Unique;
	}
}
