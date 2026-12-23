// Include
#include "approachside.h"

// Game
namespace Game {
	float ApproachSide(uint32_t agent, uint32_t attempt) {
		constexpr float spread = 1.f;
		constexpr uint32_t attempts = 8; // Its own, straight, and three to either side

		const auto turn = attempt % attempts;
		if (turn == 0) {
			return (static_cast<float>(agent % 4) - 1.5f) * spread;
		}
		const auto step = static_cast<float>(turn / 2) * spread;
		return turn % 2 == 0 ? step : -step;
	}
}
