
// Include
#include "arenalimits.h"

#include <algorithm>

// Game
namespace Game {
	float ArenaLimits::LimitScale(float bought) {
		return std::min(bought, mostOfClass);
	}
}
