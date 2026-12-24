
#ifndef _GAME_SPHERESWEEP_HEADER
#define _GAME_SPHERESWEEP_HEADER

// Include
#include <glm/glm.hpp>

#include <optional>

// Game
namespace Game {
	// SphereSweep
	// A ball that moves along a straight line, and where it first touches a triangle or a box. Both sides
	// of a triangle count.
	class SphereSweep {
		public:
			struct Contact {
				float progress = 0;  // From 0 at the start of the line to 1 at its end
				glm::vec3 point {};  // Where the surface is touched
			};

			SphereSweep(const glm::vec3& from, const glm::vec3& to, float radius);

			std::optional<Contact> Touch(const glm::vec3& a, const glm::vec3& b, const glm::vec3& c) const;
			// Whether the ball comes near a box before it has gone this far. It may say yes at a corner it just misses.
			bool MayTouch(const glm::vec3& minimum, const glm::vec3& maximum, float progress) const;

		private:
			std::optional<Contact> TouchFace(const glm::vec3& a, const glm::vec3& b, const glm::vec3& c) const;
			std::optional<Contact> TouchEdge(const glm::vec3& a, const glm::vec3& b) const;
			std::optional<Contact> TouchCorner(const glm::vec3& corner) const;

		private:
			glm::vec3 mFrom;
			glm::vec3 mPath;
			float mRadius;
	};
}

#endif
