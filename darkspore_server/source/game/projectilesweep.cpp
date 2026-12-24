
// Include
#include "projectilesweep.h"
#include "boxentry.h"

#include <algorithm>
#include <cmath>

namespace {
	// Hits closer together than this count as the same distance, so rounding cannot decide
	// which of two stacked mobs is hit.
	constexpr float distanceStep = 0.001f;
}

// Game
namespace Game {
	// ProjectileSweep
	ProjectileSweep::ProjectileSweep(const glm::vec3& from, const glm::vec3& to, const glm::vec3& halfExtent, uint32_t intendedId) :
		mFrom(from), mTo(to), mHalfExtent(halfExtent), mIntendedId(intendedId) {}

	std::vector<SweepHit> ProjectileSweep::Find(const std::vector<SweepTarget>& targets) const {
		const glm::vec3 path = mTo - mFrom;
		const float pathLength = glm::length(path);

		std::vector<SweepHit> hits;
		for (const auto& target : targets) {
			// Seen from the target, so its box lies straight.
			const auto toTarget = glm::conjugate(target.orientation);
			const auto entry = FindBoxEntry(toTarget * (mFrom - target.position), toTarget * path,
				target.minimum - mHalfExtent, target.maximum + mHalfExtent);
			if (entry) {
				hits.push_back({ target.id, *entry * pathLength, mFrom + path * *entry });
			}
		}

		const auto step = [](const SweepHit& hit) {
			return std::llround(hit.distance / distanceStep);
		};
		std::sort(hits.begin(), hits.end(), [&](const SweepHit& left, const SweepHit& right) {
			if (step(left) != step(right)) {
				return step(left) < step(right);
			}
			if ((left.id == mIntendedId) != (right.id == mIntendedId)) {
				return left.id == mIntendedId;
			}
			return left.id < right.id;
		});
		return hits;
	}
}
