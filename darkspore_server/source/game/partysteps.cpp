
// Include
#include "partysteps.h"

// Game
namespace Game {
	void PartySteps::Reach(Step step, uint8_t place, uint64_t now) {
		auto& [places, countdown] = mReached[static_cast<size_t>(step)];
		places |= 1 << place;
		countdown.Start(now);
	}

	void PartySteps::Forget(uint8_t place) {
		for (auto& [places, countdown] : mReached) {
			places &= ~(1 << place);
			if (places == 0) {
				countdown.Stop();
			}
		}
	}

	bool PartySteps::TakeComplete(Step step, uint8_t neededPlaces) {
		auto& [places, countdown] = mReached[static_cast<size_t>(step)];
		if (neededPlaces == 0 || (places & neededPlaces) != neededPlaces) {
			return false;
		}
		places = 0;
		countdown.Stop();
		return true;
	}

	uint8_t PartySteps::GetLate(Step step, uint8_t neededPlaces, uint64_t now) const {
		return mReached[static_cast<size_t>(step)].countdown.IsOver(now) ? GetMissing(step, neededPlaces) : 0;
	}

	std::optional<uint32_t> PartySteps::TakeWarning(Step step, uint8_t neededPlaces, uint64_t now) {
		return GetMissing(step, neededPlaces) != 0 ? mReached[static_cast<size_t>(step)].countdown.TakeWarning(now) : std::nullopt;
	}

	bool PartySteps::HasAnyReached(Step step, uint8_t places) const {
		return (mReached[static_cast<size_t>(step)].places & places) != 0;
	}

	uint8_t PartySteps::GetMissing(Step step, uint8_t neededPlaces) const {
		const auto places = mReached[static_cast<size_t>(step)].places;
		return (places & neededPlaces) != 0 ? neededPlaces & ~places : 0;
	}
}
