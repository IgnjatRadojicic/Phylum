
#ifndef _GAME_DIRECTORSTATE_HEADER
#define _GAME_DIRECTORSTATE_HEADER

// Include
#include "raknet/types.h"

#include <cstdint>
#include <optional>

// Game
namespace Game {
	// EncounterSituation
	// What goes on in a level now.
	struct EncounterSituation {
		struct Leader {
			uint32_t id = 0;
			bool isCaptain = false;
			bool isUp = false; // Alive, or between two forms
		};

		uint32_t wave = 0; // Of the horde that is out, from 1. Without a horde 0
		std::optional<Leader> leader {}; // The planet's boss or a captain, once there
		bool isWon = false;
	};

	// DirectorState
	// What the clients are told of it. They choose the music by it (0x4e64d0): the game's own music program, a readable text in
	// Audio.package, plays fight music only in a horde, a sting for each new wave, a track of its own while a captain is up,
	// and the boss theme only for a planet's boss. In films of 1-1 and 1-2 the captain's track begins with him, and
	// after his death the horde's music comes back.
	class DirectorState {
		public:
			static RakNet::cAIDirector Of(const EncounterSituation& situation);
	};
}

#endif
