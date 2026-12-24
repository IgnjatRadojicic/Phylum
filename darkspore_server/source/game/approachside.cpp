// Include
#include "approachside.h"

#include <algorithm>

// Game
namespace Game {
	float ApproachSide(uint32_t agent, uint32_t attempt, float stopDistance) {
		constexpr float spread = 1.f;
		constexpr float fullTurnWithin = 4.f; // As close as those that bite stop
		constexpr uint32_t attempts = 8; // Its own, straight, and three to either side

		const auto turn = attempt % attempts;
		if (turn == 0) {
			return (static_cast<float>(agent % 4) - 1.5f) * spread * fullTurnWithin / std::max(stopDistance, fullTurnWithin);
		}
		const auto step = static_cast<float>(turn / 2) * spread;
		return turn % 2 == 0 ? step : -step;
	}
}
