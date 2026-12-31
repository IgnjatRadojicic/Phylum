
#ifndef _GAME_VARIANTCHECK_HEADER
#define _GAME_VARIANTCHECK_HEADER

// Include
#include <vector>

// Game
namespace Game {
	// Tries what ScriptVariants does for each hero, and some of ScriptBalance and ScriptCorrections, with the game's own
	// scripts and a world that only notes what happens. The numbers expected are EA's. Each script returns "good" or what it
	// saw instead.
	struct VariantCheck {
		const char* name;
		const char* script;
	};

	const std::vector<VariantCheck>& VariantChecks();
}

#endif
