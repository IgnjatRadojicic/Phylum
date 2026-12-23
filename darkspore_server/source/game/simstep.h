#ifndef _GAME_SIMSTEP_HEADER
#define _GAME_SIMSTEP_HEADER

// Include
#include <cstdint>

// Game
namespace Game::SimStep {
	// The game's scripts count time in simulation steps: they add nTimeManager.GetSimTimeDt() and
	// yield until the next step (client 0x9ffa30). Lua is updated far more often than that, so a yield
	// has to wait for the step to change, or everything counted this way runs too fast.
	constexpr uint64_t Milliseconds = 50;
	constexpr double Seconds = Milliseconds / 1000.0;

	// The number of the step that is running at this time.
	constexpr uint64_t At(uint64_t milliseconds) {
		return milliseconds / Milliseconds;
	}
}

#endif
