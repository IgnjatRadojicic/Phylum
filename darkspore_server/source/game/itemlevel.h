
#ifndef _GAME_ITEMLEVEL_HEADER
#define _GAME_ITEMLEVEL_HEADER

// Include
#include "sporenet/partrarity.h"

#include <cstdint>

// Game
namespace Game {
	// ItemLevel
	// How strong an item found at a difficulty (1 for 1-1, 72 for the last) is, as the client counts it
	// (Darkspore.exe 0x9cadd0) with the numbers of LootPreferences.
	class ItemLevel {
		public:
			static constexpr uint32_t planetsPerWorld = 4;

			static uint32_t World(uint32_t difficulty);

			// The planet of its world, from 1.
			static uint32_t Planet(uint32_t difficulty);

			// Ten for each world and one for each planet.
			static uint32_t Step(uint32_t difficulty);

			// planets is how many were finished in a row, for a reward; isFromBoss is for what a boss drops.
			static uint32_t Of(uint32_t difficulty, SporeNet::PartRarity rarity, uint32_t planets = 0, bool isFromBoss = false);
	};
}

#endif
