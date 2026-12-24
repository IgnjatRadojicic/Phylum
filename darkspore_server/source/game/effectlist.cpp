// Include
#include "effectlist.h"

#include <algorithm>

// Game
namespace Game {
	// EffectList
	std::optional<uint8_t> EffectList::Add(uint32_t effect) {
		if (effect == 0) {
			return std::nullopt;
		}

		const auto free = std::ranges::find(mEffects, 0u);
		if (free == mEffects.end()) {
			return std::nullopt;
		}

		*free = effect;
		return static_cast<uint8_t>(free - mEffects.begin());
	}

	std::optional<uint8_t> EffectList::Remove(uint32_t effect) {
		if (effect == 0) {
			return std::nullopt;
		}

		const auto found = std::ranges::find(mEffects, effect);
		if (found == mEffects.end()) {
			return std::nullopt;
		}

		*found = 0;
		return static_cast<uint8_t>(found - mEffects.begin());
	}

	bool EffectList::RemoveAt(uint8_t place) {
		if (place >= PlaceCount || mEffects[place] == 0) {
			return false;
		}

		mEffects[place] = 0;
		return true;
	}
}
