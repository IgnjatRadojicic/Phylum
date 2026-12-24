#ifndef _GAME_WALKCHECK_HEADER
#define _GAME_WALKCHECK_HEADER

// Include
#include <filesystem>

// Game
namespace Game {
	class Instance;

	// WalkCheck
	// Walks real enemies through the game's tick, with no game client, and writes whether they keep off each
	// other.
	class WalkCheck {
		public:
			static void Run(Instance& game, const std::filesystem::path& reportPath);
	};
}

#endif
