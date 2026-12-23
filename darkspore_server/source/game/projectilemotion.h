
#ifndef _GAME_PROJECTILEMOTION_HEADER
#define _GAME_PROJECTILEMOTION_HEADER

// Include
#include <glm/glm.hpp>

#include <cstdint>
#include <optional>

// Game
namespace Game {
	// ProjectileMotion
	// How the client changes a shot's velocity each frame (0xa2fc20 straight, 0xa30450 homing). The
	// client flies its own copy, so the server has to follow the same rules to find the same hits.
	class ProjectileMotion {
		public:
			// Radians per second, for a homing shot whose script gives no turn rate (0x15ba0e4).
			static constexpr float DefaultTurnRate = 3.14159274f;

			// The speed grows before the shot moves, along the way it already flies.
			static glm::vec3 Accelerate(const glm::vec3& velocity, float acceleration, float seconds);

			// Turns level by at most this angle and keeps the speed. Its climb is the direction's at
			// once (0xa2e8b0). Within about 8 degrees the client leaves a shot as it is.
			static glm::vec3 TurnToward(const glm::vec3& velocity, const glm::vec3& direction, float maxRadians);

			// The same speed along ground that climbs this much over this stretch, for a shot that rolls
			// (0xa31750). Nothing when it is a wall: the ground's normal points up by less than 0.2.
			static std::optional<glm::vec3> RollAlong(const glm::vec3& velocity, float stretch, float climb);

			// How a homing shot weaves (0xa2ec2f): how far in the first byte, which way each turn goes
			// in the second. The client reads them one by one (0xa2e770).
			static uint32_t PackWeave(float eccentricity, uint8_t turns);
	};
}

#endif
