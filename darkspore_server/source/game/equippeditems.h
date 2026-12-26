
#ifndef _GAME_EQUIPPEDITEMS_HEADER
#define _GAME_EQUIPPEDITEMS_HEADER

// Include
#include "herogear.h"
#include "sporenet/part.h"

#include <optional>

// Game
namespace Game {
	class PlayerClass;

	// Nothing for one that the loot tables do not have.
	std::optional<MeasuredItem> Measure(const SporeNet::Part& part, const PlayerClass& hero);

	// What a hero gets from the items its player put on it.
	HeroGear GetHeroGear(const SporeNet::Parts& parts, uint32_t creatureId, const PlayerClass& hero);
}

#endif
