
#ifndef _GAME_CRYSTALEFFECTS_HEADER
#define _GAME_CRYSTALEFFECTS_HEADER

// Include
#include <cstdint>
#include <unordered_map>
#include <vector>

// Game
namespace Game {
	class Instance;
	class Player;

	// CrystalEffects
	// What the crystals in a player's grid do for the hero on the field: each is a modifier of the game's
	// own, stronger for each line of one colour it is part of (Darkspore.exe 0xa17e80, 0xa17d60).
	class CrystalEffects {
		public:
			explicit CrystalEffects(Instance& game);

			// After the grid or the hero on the field changed.
			void Refresh(const Player& player);

		private:
			Instance& mGame;
			std::unordered_map<uint8_t, std::vector<uint32_t>> mModifiers; // By player
	};
}

#endif
