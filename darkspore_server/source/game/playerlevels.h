
#ifndef _GAME_PLAYERLEVELS_HEADER
#define _GAME_PLAYERLEVELS_HEADER

// Include
#include <cstdint>

// Game
namespace Game {
	// PlayerLevels
	// The player's own level (the game's "Crogenitor level") by the experience of the account.
	class PlayerLevels {
		public:
			static constexpr uint32_t highest = 100;

			// As the client counts it (Darkspore.exe 0x9cea00).
			static uint32_t Of(uint32_t experience);

			// Heroes a player may choose for reaching the level: one for each after the tutorial's (Darkspin's).
			static uint32_t HeroesFor(uint32_t level);

			// With more than this the client would show level 1.
			static uint32_t MostExperience();
	};
}

#endif
