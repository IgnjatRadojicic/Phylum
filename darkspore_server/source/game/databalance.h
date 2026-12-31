
#ifndef _GAME_DATABALANCE_HEADER
#define _GAME_DATABALANCE_HEADER

// Include
#include <pugixml.hpp>

#include <cstdint>

// Game
namespace Game {
	// DataBalance
	// Values of the game's data that we set differently, by the project owner's choice (docs/balance.md). They are laid over
	// a file once it is read; the file stays as it is. ScriptBalance does the same for the scripts.
	struct DataBalance {
		static constexpr float extraEliteChance = 0.01f; // For each star

		static void ApplyToClassAttributes(uint32_t id, pugi::xml_node attributes);
		static void ApplyToNonPlayerClass(uint32_t id, pugi::xml_node npcClass);
		static void ApplyToSuffix(uint32_t suffix, pugi::xml_node item);
	};
}

#endif
