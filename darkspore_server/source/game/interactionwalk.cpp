
// Include
#include "interactionwalk.h"

// Game
namespace Game {
	void InteractionWalk::Start(uint32_t heroId, uint32_t objectId, uint64_t nowMs) {
		mWalks.insert_or_assign(heroId, Walk { objectId, nowMs + timeoutMs });
	}

	void InteractionWalk::Forget(uint32_t heroId) {
		mWalks.erase(heroId);
	}

	std::optional<uint32_t> InteractionWalk::Arrive(uint32_t heroId, bool isInRange, uint64_t nowMs) {
		const auto it = mWalks.find(heroId);
		if (it == mWalks.end()) {
			return std::nullopt;
		}
		const auto walk = it->second;
		const bool isOver = nowMs >= walk.untilMs;
		if (isOver || isInRange) {
			mWalks.erase(it);
		}
		return isInRange && !isOver ? std::optional(walk.objectId) : std::nullopt;
	}

	std::optional<uint32_t> InteractionWalk::GetTargetId(uint32_t heroId) const {
		const auto it = mWalks.find(heroId);
		return it == mWalks.end() ? std::nullopt : std::optional(it->second.objectId);
	}
}
