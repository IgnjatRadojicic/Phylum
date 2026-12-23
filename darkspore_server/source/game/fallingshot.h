
#ifndef _GAME_FALLINGSHOT_HEADER
#define _GAME_FALLINGSHOT_HEADER

// Include
#include <glm/glm.hpp>

#include <optional>

// Game
namespace Game {
	// FallingShot
	// Where a shot that comes down from above lands (Thunderstorm's bolts, falling rocks). The server
	// has no level geometry, so the caller gives the height of the ground. Shots that fly across the
	// level never land here: on a slope a flat ground would stop them short.
	class FallingShot {
		public:
			FallingShot(const glm::vec3& from, const glm::vec3& direction, float range);

			bool IsFalling() const;
			std::optional<glm::vec3> LandingAt(float groundHeight) const;

		private:
			glm::vec3 mFrom;
			glm::vec3 mDirection;
			float mRange;
	};
}

#endif
