
// Include
#include "thinkclock.h"

#include "cooldowntable.h"

#include <utility>

// Game
namespace Game {
	bool ThinkClock::IsTime(uint64_t now, bool isCasting, const CooldownTable& cooldowns) {
		const bool isCastOver = std::exchange(mWasCasting, isCasting) && !isCasting;
		if (now < mHeldUntil || (now < mNext && !isCastOver && !cooldowns.HasEndedSince(mLast, now))) {
			return false;
		}
		mLast = now;
		mNext = now + interval;
		return true;
	}

	void ThinkClock::Hold(uint64_t now) {
		mHeldUntil = now + interval;
	}
}
