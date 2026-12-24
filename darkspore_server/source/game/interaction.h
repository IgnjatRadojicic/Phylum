
#ifndef _GAME_INTERACTION_HEADER
#define _GAME_INTERACTION_HEADER

// Include
#include <cstdint>

// Game
namespace Game {
	// Interaction
	// What became of a player's order to use an object: the ability it uses it with, and how long that holds the hero.
	struct Interaction {
		enum class State { Refused, Walking, Using };

		State state = State::Refused;
		uint32_t abilityId = 0;
		uint64_t holdMs = 0;
	};
}

#endif
