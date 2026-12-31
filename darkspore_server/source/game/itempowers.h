
#ifndef _GAME_ITEMPOWERS_HEADER
#define _GAME_ITEMPOWERS_HEADER

// Include
#include <cstdint>
#include <vector>

// Game
namespace Game {
	// ItemPower
	// What a unique item does besides its values: it raises its hero's squad ability to a rank, or keeps
	// one of the game's own modifiers running on the hero that wears it.
	struct ItemPower {
		uint16_t suffix = 0;
		uint32_t ability = 0;
		uint32_t rank = 0;
		uint32_t modifier = 0;
	};

	// Null for a suffix without one.
	const ItemPower* FindItemPower(uint16_t suffix);

	// The ranks that items raise this ability to, or none.
	std::vector<uint32_t> ItemRanks(uint32_t ability);
}

#endif
