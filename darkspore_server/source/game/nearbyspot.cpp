// Include
#include "nearbyspot.h"

#include <algorithm>
#include <cmath>
#include <numbers>

// Game
namespace Game::NearbySpot {
	glm::vec3 InSquare(const glm::vec3& center, const glm::quat& orientation, float range, float acrossRoll, float alongRoll) {
		const float reach = std::max(range, 0.f);
		return center + orientation * glm::vec3((acrossRoll * 2 - 1) * reach, (alongRoll * 2 - 1) * reach, 0.f);
	}

	glm::vec3 InCircle(const glm::vec3& center, float range, float directionRoll, float distanceRoll) {
		const float angle = directionRoll * 2 * std::numbers::pi_v<float>;
		const float distance = distanceRoll * std::max(range, 0.f);
		return center + glm::vec3(std::cos(angle), std::sin(angle), 0.f) * distance;
	}
}
