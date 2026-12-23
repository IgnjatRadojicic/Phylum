#ifndef _GAME_THREATCHECK_HEADER
#define _GAME_THREATCHECK_HEADER

// Include
#include <filesystem>

// Game
namespace Game {
	class Instance;

	// ThreatCheck
	// Lets real mobs notice, call each other, get hurt and lose their target, with no game client, and
	// writes whom they turned to. Needs AI_MOBS on in the config.
	class ThreatCheck {
		public:
			static void Run(Instance& game, const std::filesystem::path& reportPath);
	};
}

#endif
