
// Include
#include "projectilemotion.h"

#include <algorithm>
#include <cmath>

// Game
namespace Game {
	// The client compares this cosine before it turns a shot (0xfd3ab0).
	constexpr float alignedCosine = 0.99f;
	// And how far up the ground must face for a shot to roll over it (0xfd575c).
	constexpr float steepestGround = 0.2f;

	// ProjectileMotion
	glm::vec3 ProjectileMotion::Accelerate(const glm::vec3& velocity, float acceleration, float seconds) {
		const float speed = glm::length(velocity);
		if (acceleration == 0 || speed <= 0) {
			return velocity;
		}
		return velocity * ((speed + acceleration * seconds) / speed);
	}

	std::optional<glm::vec3> ProjectileMotion::RollAlong(const glm::vec3& velocity, float stretch, float climb) {
		const glm::vec2 level(velocity.x, velocity.y);
		const float levelSpeed = glm::length(level);
		if (levelSpeed <= 0 || stretch <= 0) {
			return velocity;
		}

		const float way = std::hypot(stretch, climb);
		const float facesUp = stretch / way;
		if (facesUp < steepestGround) {
			return std::nullopt;
		}
		return glm::vec3(level * (facesUp / levelSpeed), climb / way) * glm::length(velocity);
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

	glm::vec3 HomingDelay::Advance(const glm::vec3& flying, const glm::vec3& toTarget, float speed, float delay, float seconds, float maxRadians) {
		auto direction = ProjectileMotion::TurnToward(flying, mDirection, maxRadians);
		mElapsed += seconds;
		if (mElapsed > delay) {
			mElapsed -= delay;
			mIsStanding = !mIsStanding;
			if (!mIsStanding) {
				direction = mDirection = toTarget;
			}
		}
		return direction * (mIsStanding ? StandingSpeed : speed);
	}

	uint32_t ProjectileMotion::PackWeave(float eccentricity, uint8_t turns) {
		const auto amount = static_cast<uint32_t>(std::clamp(std::lround(eccentricity * 255.f), 0l, 255l));
		return static_cast<uint32_t>(turns) << 8 | amount;
	}
}
