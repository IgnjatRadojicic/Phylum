
#ifndef _GAME_THINKCLOCK_HEADER
#define _GAME_THINKCLOCK_HEADER

// Include
#include <cstdint>

// Game
namespace Game {
	class CooldownTable;

	// ThinkClock
	// When an enemy chooses what to do: every 250 ms, as conditions are scripts and cost time (a judgement call; the
	// client's AI does not run there), and at once when its cast is over or a cooldown has ended. Films show captains
	// attack to their script's time: 2.34 s for 2.33 (5-1), 1.37 for 1.36 (4-1). By the 250 ms alone it was 2.51 and 1.51.
	class ThinkClock {
		public:
			// Asked at each update. A yes counts as having chosen.
			bool IsTime(uint64_t now, bool isCasting, const CooldownTable& cooldowns);
			// While something else controls it, and for a moment after, it does not choose.
			void Hold(uint64_t now);

		private:
			static constexpr uint64_t interval = 250;

			uint64_t mLast = 0;
			uint64_t mNext = 0;
			uint64_t mHeldUntil = 0;
			bool mWasCasting = false;
	};
}

#endif
