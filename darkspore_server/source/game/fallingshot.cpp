
// Include
#include "fallingshot.h"

// Game
namespace Game {
	// Approximate: about 45 degrees down or steeper.
	constexpr float shallowestFall = -0.7f;

	// FallingShot
	FallingShot::FallingShot(const glm::vec3& from, const glm::vec3& direction, float range) : mFrom(from), mDirection(direction), mRange(range) {
		if (const float length = glm::length(direction); length > 0) {
			mDirection /= length;
		}
	}

	bool FallingShot::IsFalling() const {
		return mDirection.z <= shallowestFall;
	}

	std::optional<glm::vec3> FallingShot::LandingAt(float groundHeight) const {
		if (!IsFalling() || mFrom.z <= groundHeight) {
			return std::nullopt;
		}

		const float distance = (groundHeight - mFrom.z) / mDirection.z;
		if (distance > mRange) {
			return std::nullopt;
		}
		return mFrom + mDirection * distance;
	}
}
