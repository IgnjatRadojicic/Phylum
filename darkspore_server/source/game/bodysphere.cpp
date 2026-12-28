
// Include
#include "bodysphere.h"

#include <cmath>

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

	std::optional<float> Entry(const glm::vec3& center, float radius, const glm::vec3& from, const glm::vec3& to) {
		const auto offset = center - from;
		const float outside = glm::dot(offset, offset) - radius * radius;
		if (outside <= 0) {
			return 0.f;
		}
		const float length = glm::distance(from, to);
		if (length <= 0) {
			return std::nullopt;
		}
		const float along = glm::dot(offset, to - from) / length;
		const float inside = along * along - outside;
		if (along <= 0 || inside < 0) {
			return std::nullopt;
		}
		const float entry = along - std::sqrt(inside);
		return entry <= length ? std::optional(entry) : std::nullopt;
	}
}
