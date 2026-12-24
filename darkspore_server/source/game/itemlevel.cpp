
// Include
#include "itemlevel.h"

#include <algorithm>

// Game
namespace Game {
	uint32_t ItemLevel::World(uint32_t difficulty) {
		return difficulty > 0 ? (difficulty - 1) / planetsPerWorld + 1 : 0;
	}

	uint32_t ItemLevel::Planet(uint32_t difficulty) {
		return difficulty > 0 ? (difficulty - 1) % planetsPerWorld + 1 : 0;
	}

	uint32_t ItemLevel::Step(uint32_t difficulty) {
		constexpr uint32_t perWorld = 10;
		return World(difficulty) * perWorld + Planet(difficulty);
	}

	uint32_t ItemLevel::Of(uint32_t difficulty, SporeNet::PartRarity rarity, uint32_t planets, bool isFromBoss) {
		constexpr int32_t perRarity = 5;
		constexpr int32_t bonus = 6; // lastMinorLevelBonus
		constexpr uint32_t mostMorePlanets = 3;
		if (difficulty == 0) {
			return tutorialLevel;
		}

		const bool isUnique = rarity >= SporeNet::PartRarity::Unique;
		const bool isLastPlanet = Planet(difficulty) == planetsPerWorld;
		// Uncommon and the plain unique are the middle: a basic item is below, the better ones above.
		const auto rank = static_cast<int32_t>(rarity) - static_cast<int32_t>(isUnique ? SporeNet::PartRarity::Unique : SporeNet::PartRarity::Uncommon);

		int32_t level = static_cast<int32_t>(Step(difficulty)) + rank * perRarity;
		if (isUnique && isLastPlanet) {
			level += bonus;
		}
		if (isFromBoss) {
			level += bonus;
		}
		if (planets > 1 && !isLastPlanet) {
			level += static_cast<int32_t>(std::min(planets - 1, mostMorePlanets));
		}
		return static_cast<uint32_t>(std::max(level, 1));
	}
}
