// Include
#include "healing.h"

// Game
namespace Game {
	float Healing::Scale() const {
		const float byHealer = isByHero ? 1.f + (mainAttribute - ignoredPoints) * coefficient : levelMultiplier;
		return byHealer * (1.f + increase);
	}
}
