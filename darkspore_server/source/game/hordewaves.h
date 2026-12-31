#ifndef _GAME_HORDEWAVES_HEADER
#define _GAME_HORDEWAVES_HEADER

// Include
#include <cstdint>

// Game
namespace Game {
	// HordeWaves
	// The course of one horde: a wave, and once that is dead the next, until the last one is.
	// The times are measured from films of the original (docs/director.md).
	class HordeWaves {
		public:
			enum class Step { Wait, Spawn, Complete };
			static constexpr uint64_t usualPause = 1800; // In milliseconds

			// The challenge of the first wave, and how much more each one after it has.
			HordeWaves(uint32_t count, float challenge, float ramp, uint64_t pause = usualPause) : mLeft(count), mChallenge(challenge), mRamp(ramp), mPause(pause) {}

			// What to do now. Spawn counts as done, and Complete comes again each time.
			Step Next(bool isAnyoneAlive, uint64_t now);

			// Whether the wave that is out, or was, is the one a captain comes with: the last but one, in films of all
			// 18 levels with a captain.
			bool IsCaptains() const { return mLeft == 1; }

			// Whether it is the last one: a horde on the way has its Mutation Agent then, in films of 2-1, 2-3 and 4-2.
			bool IsLast() const { return mLeft == 0; }

			// Of the wave that is out, or was.
			float GetChallenge() const { return mChallenge; }
			uint32_t GetNumber() const { return mNumber; } // From 1

		private:

			uint32_t mLeft;
			uint32_t mNumber = 0;
			float mChallenge;
			float mRamp;
			uint64_t mPause;
			uint64_t mClearedAt = 0;
			bool mIsFighting = false;
			bool mHasStarted = false;
	};
}

#endif
