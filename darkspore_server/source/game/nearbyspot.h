#ifndef _GAME_NEARBYSPOT_HEADER
#define _GAME_NEARBYSPOT_HEADER

// Include
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

// Game
// Random spots around an object, for creatures that wander or stroll (client 0xa0dbe0). The client
// tries up to 20 until one is free of obstacles; the server has no level geometry, so the first serves.
// The rolls are random numbers from 0 to 1.
namespace Game::NearbySpot {
	// Anywhere in the square that reaches range to each side of the object and turns with it.
	glm::vec3 InSquare(const glm::vec3& center, const glm::quat& orientation, float range, float acrossRoll, float alongRoll);

	// In any direction, at up to range.
	glm::vec3 InCircle(const glm::vec3& center, float range, float directionRoll, float distanceRoll);
}

#endif
