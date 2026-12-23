// Include
#include "aiopening.h"

#include <utility>

// Game
namespace Game {
	AIOpening::AIOpening(Start first, Start second, float secondaryChance, float roll)
		: mStart(roll < secondaryChance ? std::move(second) : std::move(first)) {}

	bool AIOpening::HasNoticed() const {
		return mNoticed;
	}

	const std::string& AIOpening::Idle() const {
		return mStart.idle;
	}

	uint32_t AIOpening::Notice() {
		mNoticed = true;
		return mStart.ability;
	}
}
