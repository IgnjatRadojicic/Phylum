
#ifndef _GAME_BOXENTRY_HEADER
#define _GAME_BOXENTRY_HEADER

// Include
#include <glm/glm.hpp>

#include <optional>

// Game
namespace Game {
	// How far along a path, from 0 to 1, a point first enters a box. Growing the box by half the size of
	// what moves lets that count as a point.
	std::optional<float> FindBoxEntry(const glm::vec3& from, const glm::vec3& path, const glm::vec3& minimum, const glm::vec3& maximum);
}

#endif
