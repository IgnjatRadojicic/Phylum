
#ifndef _GAME_SCRIPTBALANCE_HEADER
#define _GAME_SCRIPTBALANCE_HEADER

// Game
namespace Game {
	// Numbers of the game's scripts that we set differently, by the project owner's choice. Mistakes are put right in
	// ScriptCorrections; here the scripts are fine, and the fights are better with other values (docs/balance.md).
	//
	// ScriptBalance.OnRegister(name, script), OnLoaded() and OnLootRules(rules) lay them over the scripts once those are there.
	extern const char* const scriptBalance;
}

#endif
