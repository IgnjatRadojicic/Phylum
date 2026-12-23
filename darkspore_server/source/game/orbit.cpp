
// Include
#include "orbit.h"

#include <glm/gtc/quaternion.hpp>

// Game
namespace Game {
	// The client's own limit (0x102a250), on the squared distance.
	constexpr float onTopOfOwner = 0.0000152587890625f;

	Orbit::Orbit(float height, float radius, float speed) : mHeight(height), mRadius(radius == 0 ? 1 : radius), mSpeed(speed) {}

	glm::vec3 Orbit::GetDirection(const glm::vec3& owner, const glm::vec3& object, const glm::vec3& ownerForward) {
		const auto away = object - owner;
		return glm::dot(away, away) <= onTopOfOwner ? ownerForward : glm::normalize(away);
	}

	glm::vec3 Orbit::Turn(const glm::vec3& direction, const glm::vec3& ownerUp, float seconds) const {
		return glm::angleAxis(mSpeed * seconds / mRadius, ownerUp) * direction;
	}

	glm::vec3 Orbit::GetPosition(const glm::vec3& owner, const glm::vec3& direction) const {
		return owner + direction * mRadius + glm::vec3(0, 0, mHeight);
	}
}
