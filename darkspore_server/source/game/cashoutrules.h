
#ifndef _GAME_CASHOUTRULES_HEADER
#define _GAME_CASHOUTRULES_HEADER

// Include
#include "sporenet/partrarity.h"

#include <cstdint>

// Game
namespace Game {
	// CashOutOdds
	// The percent of the rolls that give more than an ordinary unique item, from the game's LootRules.lua.
	struct CashOutOdds {
		uint32_t rare = 0;
		uint32_t epic = 0; // Part of the rare ones
	};

	// CashOutRules
	class CashOutRules {
		public:
			static constexpr uint32_t planetsPerWorld = 4;
			static constexpr uint32_t mostItems = 4;

			// One for each planet since the ship.
			static uint32_t ItemCount(uint32_t planets);
			// The client works out the same number for the button ("LVL 11").
			static uint32_t ItemLevel(uint32_t levelIndex, uint32_t planets);
			// The world, which the rules' table of epic chances goes by.
			static uint32_t World(uint32_t levelIndex);
			// A roll from 1 to 100, which the screen shows next to the item.
			static SporeNet::PartRarity RarityOf(uint32_t roll, const CashOutOdds& odds);
	};
}

#endif
