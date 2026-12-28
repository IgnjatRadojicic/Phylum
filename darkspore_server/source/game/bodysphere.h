
#ifndef _GAME_BODYSPHERE_HEADER
#define _GAME_BODYSPHERE_HEADER

// Include
#include <glm/glm.hpp>

#include <optional>

// Game
namespace Game {
	// How large an object counts when something looks for objects around a point (an area attack, a
	// cone). The game keeps every object as one ball around its position, its feet, that reaches the
	// furthest corner of its body (client 0x9d8220), so a tall one is hit from further away than its
	// width suggests. In metres, before the object's scale.
	namespace BodySphere {
		// Of a size class: its full width, depth and height.
		float RadiusOfSize(const glm::vec3& size);

		// Of a noun with a box of its own, from the box's two corners.
		float RadiusOfBox(const glm::vec3& min, const glm::vec3& max);

		// How far along a line it comes into a ball, 0 when it starts in it. Nothing when it passes by or
		// ends before (client 0x9f8080).
		std::optional<float> Entry(const glm::vec3& center, float radius, const glm::vec3& from, const glm::vec3& to);
	}
}

#endif
