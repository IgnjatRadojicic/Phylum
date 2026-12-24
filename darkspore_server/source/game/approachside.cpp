
// Include
#include "approachside.h"

#include <algorithm>
#include <cmath>

// Game
namespace Game {
	namespace {
		constexpr float besideWithin = 4.f; // As close as those that bite stop

		float ChooseSide(uint32_t agent, uint32_t attempt) {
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

	Approach ChooseApproach(uint32_t agent, uint32_t attempt, float stopDistance, float distanceNow) {
		constexpr float nearer = 0.6f;

		if (stopDistance <= besideWithin) {
			return { ChooseSide(agent, attempt), stopDistance };
		}
		if (attempt == 0 && distanceNow > stopDistance) {
			return { 0.f, stopDistance };
		}
		const auto steps = static_cast<float>(std::max(attempt, 1u));
		if (const float distance = std::min(distanceNow, stopDistance) * std::pow(nearer, steps); distance > besideWithin) {
			return { 0.f, distance };
		}
		return { ChooseSide(agent, attempt), besideWithin };
	}
}
