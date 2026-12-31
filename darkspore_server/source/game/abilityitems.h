
#ifndef _GAME_ABILITYITEMS_HEADER
#define _GAME_ABILITYITEMS_HEADER

// Include
#include "itemroller.h"

#include <vector>

// Game
namespace Game {
	// AbilityItems
	// New suffixes that give a hero's ability one of its two variants, for heroes without such an item in the game's own
	// data. The game shows them only to a player who has the launcher's add-on, others see "***". What they do to
	// the ability is in ItemPower and ScriptVariants (docs/variants.md).
	struct AbilityItems {
		// Leaves the list sorted by number.
		static void Add(std::vector<ItemPiece>& suffixes);
	};
}

#endif
