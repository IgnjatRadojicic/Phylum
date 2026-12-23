
// Include
#include "featurelocks.h"

#include <algorithm>

// Game
namespace Game {
	namespace {
		constexpr uint32_t afterTutorial = 3;
		constexpr uint32_t withOwnSquadAbility = 5;
		constexpr uint32_t firstSquadPlace = 6;

		// The levels whose scripts open something, counted from 1-1.
		constexpr uint32_t squadAbilityLevel = 2;
		constexpr uint32_t crystalLevel = 3;
		constexpr uint32_t overdriveLevel = 5;
	}

	FeatureLocks FeatureLocks::After(uint32_t levelsWon) {
		FeatureLocks locks;
		if (levelsWon == 0) {
			locks.mOpenAbilities = afterTutorial;
		} else if (levelsWon < squadAbilityLevel) {
			locks.mOpenAbilities = withOwnSquadAbility;
		}
		locks.mAreCrystalsLocked = levelsWon < crystalLevel;
		return locks;
	}

	FeatureLocks FeatureLocks::InTutorial() {
		FeatureLocks locks;
		locks.mOpenAbilities = 1;
		locks.mOpenHeroes = 1;
		locks.mAreCrystalsLocked = true;
		return locks;
	}

	bool FeatureLocks::IsOverdriveLockedAfter(uint32_t levelsWon) {
		return levelsWon < overdriveLevel;
	}

	void FeatureLocks::UnlockNextAbility() {
		if (++mOpenAbilities > withOwnSquadAbility) {
			mOpenAbilities = allAbilities;
		}
	}

	void FeatureLocks::UnlockCrystals() {
		mAreCrystalsLocked = false;
	}

	void FeatureLocks::UnlockSecondHero() {
		mOpenHeroes = std::max(mOpenHeroes, 2u);
	}

	bool FeatureLocks::IsAbilityOpen(uint32_t place, uint32_t heroInSquad) const {
		return place < mOpenAbilities || (mOpenAbilities == withOwnSquadAbility && place == firstSquadPlace + heroInSquad);
	}
}
