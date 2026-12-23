
// Include
#include "projectilemotion.h"

#include <algorithm>
#include <cmath>

// Game
namespace Game {
	// The client compares this cosine before it turns a shot (0xfd3ab0).
	constexpr float alignedCosine = 0.99f;

	// ProjectileMotion
	glm::vec3 ProjectileMotion::Accelerate(const glm::vec3& velocity, float acceleration, float seconds) {
		const float speed = glm::length(velocity);
		if (acceleration == 0 || speed <= 0) {
			return velocity;
		}
		return velocity * ((speed + acceleration * seconds) / speed);
	}

	glm::vec3 ProjectileMotion::TurnToward(const glm::vec3& velocity, const glm::vec3& direction, float maxRadians) {
		const glm::vec2 flying(velocity.x, velocity.y);
		const glm::vec2 wanted(direction.x, direction.y);
		const float flyingLength = glm::length(flying);
		const float wantedLength = glm::length(wanted);
		if (flyingLength <= 0 || wantedLength <= 0) {
			return velocity;
		}

		const auto from = flying / flyingLength;
		const auto to = wanted / wantedLength;
		const float cosine = glm::dot(from, to);
		if (cosine > alignedCosine) {
			return velocity;
		}

		const float side = from.x * to.y - from.y * to.x;
		const float angle = std::copysign(std::min(std::acos(std::clamp(cosine, -1.f, 1.f)), maxRadians), side);
		const float c = std::cos(angle);
		const float s = std::sin(angle);
		const glm::vec3 turned(from.x * c - from.y * s, from.x * s + from.y * c, direction.z);
		return glm::normalize(turned) * glm::length(velocity);
	}

	uint32_t ProjectileMotion::PackWeave(float eccentricity, uint8_t turns) {
		const auto amount = static_cast<uint32_t>(std::clamp(std::lround(eccentricity * 255.f), 0l, 255l));
		return static_cast<uint32_t>(turns) << 8 | amount;
	}
}
