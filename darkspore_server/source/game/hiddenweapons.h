
#ifndef _GAME_HIDDENWEAPONS_HEADER
#define _GAME_HIDDENWEAPONS_HEADER

// Include
#include "itemroller.h"

#include <vector>

// Game
namespace Game {
	// HiddenWeapons
	// Each hero has two unique weapons that differ only in name and look, and the game keeps the second from dropping with a
	// level nobody reaches. Here the second drops in place of the first. Weapons that a player has already stay.
	struct HiddenWeapons {
		static void Offer(std::vector<ItemPiece>& parts); // Sorted by number
	};
}

#endif
