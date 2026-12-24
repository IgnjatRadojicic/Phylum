
// Include
#include "partysteps.h"

// Game
namespace Game {
	void PartySteps::Reach(Step step, uint8_t place) {
		mReached[static_cast<size_t>(step)] |= 1 << place;
	}

	void PartySteps::Forget(uint8_t place) {
		for (auto& places : mReached) {
			places &= ~(1 << place);
		}
	}

	bool PartySteps::TakeComplete(Step step, uint8_t neededPlaces) {
		auto& places = mReached[static_cast<size_t>(step)];
		if (neededPlaces == 0 || (places & neededPlaces) != neededPlaces) {
			return false;
		}
		places = 0;
		return true;
	}
}
