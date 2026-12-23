
#ifndef _GAME_ORBIT_HEADER
#define _GAME_ORBIT_HEADER

// Include
#include <glm/glm.hpp>

// Game
namespace Game {
	// Orbit
	// How something circles its owner, such as a drone or the end of a turret's beam (client 0xa2f2f0). The
	// client flies it on its own, so the server only follows along.
	class Orbit {
		public:
			// Without a radius the client takes 1.
			Orbit(float height, float radius, float speed);

			// From the owner to where the object is. Right on top of the owner, it is the way the owner faces.
			static glm::vec3 GetDirection(const glm::vec3& owner, const glm::vec3& object, const glm::vec3& ownerForward);

			// The direction after some seconds. The speed is along the circle, so a wide one takes longer.
			glm::vec3 Turn(const glm::vec3& direction, const glm::vec3& ownerUp, float seconds) const;
			glm::vec3 GetPosition(const glm::vec3& owner, const glm::vec3& direction) const;

		private:
			float mHeight;
			float mRadius;
			float mSpeed;
	};
}

#endif
