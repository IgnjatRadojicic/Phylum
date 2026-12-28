
// Include
#include "chainrun.h"

#include <algorithm>

// Game
namespace Game {
	void ChainRun::Add(const Medals& medals, const Players& deeds, const PlayerEarnings& earnings) {
		++mPlanets;
		for (size_t i = 0; i < mMedals.size(); ++i) {
			mMedals[i].bronze += medals[i].bronze;
			mMedals[i].silver += medals[i].silver;
			mMedals[i].gold += medals[i].gold;
			mEarnings[i] += earnings[i];

			auto& sum = mDeeds[i];
			sum.playerIndex = deeds[i].playerIndex;
			sum.kills += deeds[i].kills;
			sum.damageDealt += deeds[i].damageDealt;
			sum.damageTaken += deeds[i].damageTaken;
			sum.healingDone += deeds[i].healingDone;
			sum.healingReceived += deeds[i].healingReceived;
		}
	}

	uint8_t ChainRun::MostPlanets(uint32_t fuelTanks) {
		// Two without an upgrade (Darkspin's).
		return static_cast<uint8_t>(std::clamp<uint32_t>(fuelTanks, 2, unlimited));
	}

	bool ChainRun::CanFlyOn(uint32_t mostPlanets) const {
		return mostPlanets >= unlimited || mPlanets < mostPlanets;
	}
}
