
// Include
#include "arenareward.h"

#include <algorithm>

// Game
namespace Game::ArenaReward {
	uint32_t DNA(uint32_t level, bool hasWon, size_t players, uint64_t fought) {
		constexpr uint32_t perLevel = 10;
		constexpr uint64_t shortMatch = 3 * 60 * 1000; // ms
		if (level == 0) {
			return 0;
		}
		auto dna = level * perLevel;
		if (!hasWon) {
			dna /= 2;
		} else if (players == 4) {
			dna += dna / 2;
		}
		if (players == 2) {
			dna /= 2;
		}
		if (fought < shortMatch) {
			dna /= 2;
		}
		return std::max(1u, dna);
	}
}
