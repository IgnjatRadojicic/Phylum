
// Include
#include "bodysphere.h"

// Game
namespace Game::BodySphere {
	float RadiusOfSize(const glm::vec3& size) {
		// The size classes are as deep as they are wide; the game reads the width for both.
		const float halfWidth = size.x * 0.5f;
		return glm::length(glm::vec3(halfWidth, halfWidth, size.z));
	}

	float RadiusOfBox(const glm::vec3& min, const glm::vec3& max) {
		return glm::length(glm::max(glm::abs(min), glm::abs(max)));
	}
}
