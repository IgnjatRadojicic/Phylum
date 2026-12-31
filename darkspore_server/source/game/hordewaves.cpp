// Include
#include "hordewaves.h"

// Game
namespace Game {
	HordeWaves::Step HordeWaves::Next(bool isAnyoneAlive, uint64_t now) {
		if (mIsFighting && !isAnyoneAlive) {
			mIsFighting = false;
			mClearedAt = now;
		}
		if (mIsFighting) {
			return Step::Wait;
		}
		if (mLeft == 0) {
			return Step::Complete;
		}
		if (mHasStarted && now - mClearedAt < mPause) {
			return Step::Wait;
		}
		if (mHasStarted) {
			mChallenge += mRamp;
		}
		mHasStarted = true;
		mIsFighting = true;
		--mLeft;
		++mNumber;
		return Step::Spawn;
	}
}
