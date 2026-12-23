
// Include
#include "gravityfield.h"

#include <algorithm>
#include <cmath>

// Game
namespace Game {
	namespace {
		constexpr float smallest = 1.52587890625e-05f;
	}

	glm::vec3 GravityField::PushOn(const Body& self, const Body& other, bool isWalking) const {
		if (!IsOn()) {
			return {};
		}
		// Level only: the client takes the height from the same object twice.
		const glm::vec3 away(other.position.x - self.position.x, other.position.y - self.position.y, 0.f);
		const float distance = glm::length(away);
		const float gap = std::max(distance - (other.footprint + self.footprint), 0.f);
		const float share = (radius - gap) / radius;
		if (share < smallest) {
			return {};
		}
		return away / (distance + smallest) * (share * (isWalking ? forceForMover : force));
	}

	float GravityField::WalkingScale(const glm::vec3& push, const glm::vec3& facing) {
		constexpr float strongest = 0.8f;
		constexpr float slowest = 0.1f;
		constexpr float fastest = 2.f;

		const float strength = glm::length(push);
		if (strength == 0 || glm::length(facing) == 0) {
			return 1.f;
		}
		const auto held = strength > strongest ? push * (strongest / strength) : push;
		const auto forward = glm::normalize(facing);
		const float along = glm::dot(held, forward);
		const float across = held.x * forward.y - held.y * forward.x;
		return std::clamp(std::sqrt(1.f - across * across) + along, slowest, fastest);
	}
}
