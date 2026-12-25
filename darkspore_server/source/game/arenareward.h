
#ifndef _GAME_ARENAREWARD_HEADER
#define _GAME_ARENAREWARD_HEADER

// Include
#include <cstddef>
#include <cstdint>

// Game
namespace Game::ArenaReward {
	// What a player earns with a PvP match they stayed in to the end. EA's rule was on their servers only: this is Darkspin's.
	uint32_t DNA(uint32_t level, bool hasWon, size_t players, uint64_t fought);
}

#endif
