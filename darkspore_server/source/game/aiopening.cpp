// Include
#include "aiopening.h"

#include <utility>

// Game
namespace Game {
	AIOpening::AIOpening(Start first, Start second, uint32_t subsequentAbility, float secondaryChance, float roll)
		: mStart(roll < secondaryChance ? std::move(second) : std::move(first)), mSubsequentAbility(subsequentAbility) {}

	bool AIOpening::IsFighting() const {
		return mState == State::Fighting;
	}

	const std::string& AIOpening::Idle() const {
		static const std::string none;
		return mState == State::Unaware ? mStart.idle : none;
	}

	uint32_t AIOpening::Notice(bool alerted) {
		const auto before = std::exchange(mState, State::Fighting);
		if (before != State::Unaware) {
			return before == State::Lost ? mSubsequentAbility : 0;
		}
		return alerted && mStart.alertedAbility ? mStart.alertedAbility : mStart.ability;
	}

	void AIOpening::LoseEveryone() {
		if (IsFighting()) {
			mState = State::Lost;
		}
	}

	void AIOpening::Override(uint32_t ability) {
		mStart.ability = ability;
		mStart.alertedAbility = 0;
	}

	void AIOpening::Skip() {
		mState = State::Fighting;
	}
}
