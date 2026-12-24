
// Include
#include "interactionuse.h"

// Game
namespace Game {
	void InteractionUse::Start(uint32_t heroId, uint32_t objectId, uint64_t nowMs, uint64_t holdMs) {
		mUses.insert_or_assign(heroId, Use { objectId, nowMs + holdMs });
	}

	std::optional<uint64_t> InteractionUse::GetTimeLeft(uint32_t heroId, uint32_t objectId, uint64_t nowMs) const {
		const auto it = mUses.find(heroId);
		if (it == mUses.end() || it->second.objectId != objectId || nowMs >= it->second.freeAtMs + countedAfterMs) {
			return std::nullopt;
		}
		return it->second.freeAtMs > nowMs ? it->second.freeAtMs - nowMs : 0;
	}
}
