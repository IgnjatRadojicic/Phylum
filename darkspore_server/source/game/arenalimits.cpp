
// Include
#include "arenalimits.h"

#include <algorithm>

// Game
namespace Game {
	float ArenaLimits::Within(float value, float classLimit) {
		return classLimit > 0 ? std::min(value, classLimit * mostOfClass) : value;
	}

	float ArenaLimits::MaxHealth(float health, float classLimit, bool isHero) {
		return health > 0 ? std::min(isHero ? health + extraHealth : health, classLimit * mostOfClass + extraHealth) : health;
	}
}
