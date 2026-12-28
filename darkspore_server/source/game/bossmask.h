
#ifndef _GAME_BOSSMASK_HEADER
#define _GAME_BOSSMASK_HEADER

// Include
#include <cstdint>

// Game
namespace Game::BossMask {
	// The effect that leaves a planet boss's mask in the arena, 0 for whoever leaves none this way.
	// Nashira, Polaris, Orcus and the Corruptor lose theirs in their death animation, which the client plays. Those
	// of Arakna and Merak name none in 5.3.0.103, though the effects are there and films show both masks
	// falling with the boss's items.
	uint32_t EffectOf(uint32_t noun);
}

#endif
