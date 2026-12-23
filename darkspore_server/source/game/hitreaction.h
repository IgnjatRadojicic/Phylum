#ifndef _GAME_HITREACTION_HEADER
#define _GAME_HITREACTION_HEADER

// Include
#include <glm/glm.hpp>

#include <cstdint>

// Game
namespace Game {
	// The side of someone a hit came from, by where they look and where the hit went. Front when that is unknown.
	enum class HitSide : uint8_t { Front, Back, Left, Right };
	HitSide SideHit(const glm::vec3& facing, const glm::vec3& direction);

	// The animation state of someone flinching from a hit, played over whatever they are doing: one of
	// the game's twelve, by the side the hit came from and by how much of their health it took.
	// `facing` is where they look and `direction` where the hit went. See docs/damage.md.
	uint32_t HitReaction(const glm::vec3& facing, const glm::vec3& direction, float healthShare);
}

#endif
