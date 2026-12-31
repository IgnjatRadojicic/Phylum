
#ifndef _GAME_SCRIPTCORRECTIONS_HEADER
#define _GAME_SCRIPTCORRECTIONS_HEADER

// Game
namespace Game {
	// What EA got wrong in the scripts of 5.3.0.103 and put right itself later, or where its own text says something else,
	// and what its server did beside them.
	// The scripts stay as they are: the corrections are laid over them. The list is in docs/corrections.md.
	//
	// ScriptCorrections.OnRegister(name, script) corrects values when a script registers, before the server reads them.
	// ScriptCorrections.OnLoaded() corrects functions, which a script only adds after it has registered.
	extern const char* const scriptCorrections;
}

#endif
