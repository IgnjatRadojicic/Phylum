#ifndef _GAME_HORDEWAVES_HEADER
#define _GAME_HORDEWAVES_HEADER

// Include
#include <cstdint>

// Game
namespace Game {
	// HordeWaves
	// The course of one horde: a wave, and once that is dead the next, until the last one is.
	// Approximate: that a wave waits for the one before, and for how long, as Darkspin has it. EA's
	// timing was only on its servers.
	class HordeWaves {
		public:
			enum class Step { Wait, Spawn, Complete };

			explicit HordeWaves(uint32_t count) : mLeft(count) {}

			// What to do now. Spawn counts as done, and Complete comes again each time.
			Step Next(bool isAnyoneAlive, uint64_t now);

		private:
			static constexpr uint64_t pause = 500;

			uint32_t mLeft;
			uint64_t mClearedAt = 0;
			bool mIsFighting = false;
			bool mHasStarted = false;
	};
}

#endif
