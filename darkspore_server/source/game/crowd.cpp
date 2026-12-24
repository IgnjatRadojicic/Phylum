// Include
#include "crowd.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

// Game
namespace Game {
	// Crowd
	Crowd::Crowd(std::vector<Body> bodies) : mBodies(std::move(bodies)) {}

	bool Crowd::HasRoom(const glm::vec2& from, const glm::vec2& at, float radius) const {
		constexpr float rounding = 0.001f;
		return std::ranges::none_of(mBodies, [&](const Body& body) {
			const float nearest = std::min(radius + body.radius, glm::distance(from, body.position));
			return glm::distance(at, body.position) < nearest - rounding;
		});
	}

	glm::vec2 Crowd::Step(const glm::vec2& from, const glm::vec2& to, float radius) const {
		if (HasRoom(from, to, radius)) {
			return to;
		}

		// The smallest turn off the straight line that is free, to either side. Beyond a right angle it leads back.
		constexpr std::array<float, 6> turns { 15, 30, 45, 60, 75, 88 };
		const auto step = to - from;
		for (const float degrees : turns) {
			for (const float side : { degrees, -degrees }) {
				const float cosine = std::cos(glm::radians(side)), sine = std::sin(glm::radians(side));
				const auto beside = from + glm::vec2(step.x * cosine - step.y * sine, step.x * sine + step.y * cosine);
				if (HasRoom(from, beside, radius)) {
					return beside;
				}
			}
		}
		return from;
	}
}
