
#ifndef _GAME_SCRIPTVARIANTS_HEADER
#define _GAME_SCRIPTVARIANTS_HEADER

// Game
namespace Game {
	// The two variants of a hero's ability that a unique item gives, for heroes who have none in the game's scripts: ranks 5
	// and 6 are the one, 7 and 8 the other (the second of each pair seems to be for the arena). The code is our own. The
	// game's scripts stay as they are: this is laid over them (docs/variants.md). Only effects that the game has go to the
	// client, as a friend's game may not know any others.
	//
	// ScriptVariants.OnRegister(name, script) and ScriptVariants.OnLoaded() are called as those of ScriptCorrections. The
	// heroes add themselves to it, a file for each genesis.
	extern const char* const scriptVariants;
	extern const char* const scriptVariantsBio;
	extern const char* const scriptVariantsCyber;
	extern const char* const scriptVariantsNecro;
	extern const char* const scriptVariantsPlasma;
	extern const char* const scriptVariantsQuantum;
}

#endif
