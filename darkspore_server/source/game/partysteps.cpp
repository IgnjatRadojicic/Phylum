
// Include
#include "partysteps.h"

// Game
namespace Game {
	void PartySteps::Reach(Step step, uint8_t place, uint64_t now) {
		auto& [places, since] = mReached[static_cast<size_t>(step)];
		if (places == 0) {
			since = now;
		}
		places |= 1 << place;
	}

	void PartySteps::Forget(uint8_t place) {
		for (auto& [places, _] : mReached) {
			places &= ~(1 << place);
		}
	}

	bool PartySteps::TakeComplete(Step step, uint8_t neededPlaces) {
		auto& places = mReached[static_cast<size_t>(step)].places;
		if (neededPlaces == 0 || (places & neededPlaces) != neededPlaces) {
			return false;
		}
		places = 0;
		return true;
	}

	uint8_t PartySteps::GetLate(Step step, uint8_t neededPlaces, uint64_t now) const {
		const auto& [places, since] = mReached[static_cast<size_t>(step)];
		const bool isWaiting = (places & neededPlaces) != 0;
		return isWaiting && now - since >= longestWait ? neededPlaces & ~places : 0;
	}
}
