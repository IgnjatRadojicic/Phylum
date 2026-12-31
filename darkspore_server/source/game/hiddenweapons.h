
#ifndef _GAME_HIDDENWEAPONS_HEADER
#define _GAME_HIDDENWEAPONS_HEADER

// Include
#include "itemroller.h"

#include <vector>

// Game
namespace Game {
	// HiddenWeapons
	// Each hero has a finished unique weapon that the game keeps from dropping with a level nobody reaches. Here it drops
	// beside the one that always did.
	struct HiddenWeapons {
		static void Offer(std::vector<ItemPiece>& parts); // Sorted by number
	};
}

#endif
