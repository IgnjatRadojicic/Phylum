
// Include
#include "jumpwatch.h"

#include <algorithm>
#include <utility>

// Game
namespace Game {
	std::optional<JumpWatch::Report> JumpWatch::Hear(float distance, uint64_t now) {
		if (distance > farthestStep) {
			++mReport.jumps;
			mReport.farthest = std::max(mReport.farthest, distance);
		}
		if (mReport.jumps == 0 || (mToldAt && now - *mToldAt < tellEvery)) {
			return std::nullopt;
		}
		mToldAt = now;
		return std::exchange(mReport, {});
	}
}
