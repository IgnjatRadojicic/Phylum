
#ifndef _GAME_LOOT_CHECK_HEADER
#define _GAME_LOOT_CHECK_HEADER

// Include
#include <filesystem>

// Game
namespace Game {
	// Rolls items for every level of the campaign, with the game's own tables, and looks at the new ones: whether each of them comes,
	// how often, from which level on, and never for who cannot see them (--check-scripts loot).
	class LootCheck {
		public:
			static void Run(const std::filesystem::path& reportPath);
	};
}

#endif
