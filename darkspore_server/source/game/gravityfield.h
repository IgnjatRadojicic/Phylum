
#ifndef _GAME_GRAVITYFIELD_HEADER
#define _GAME_GRAVITYFIELD_HEADER

// Include
#include <glm/glm.hpp>

// Game
namespace Game {
	// GravityField
	// An object that pulls at what comes near, such as Polaris' orb (nGameObject.SetGravityForce). The client
	// works the pull out for its own hero, so the numbers have to come out the same here (0x9bec30, 0x9ea73d).
	struct GravityField {
		float radius = 0;
		float force = 0;          // On what flies. Below zero it pulls, above it pushes.
		float forceForMover = 0;  // On what walks

		bool IsOn() const { return radius != 0; }

		struct Body {
			glm::vec3 position {};
			float footprint = 0;
		};

		// The push on a body: whole where the two touch, and nothing at the edge of the field.
		glm::vec3 PushOn(const Body& self, const Body& other, bool isWalking) const;

		// A walker is not moved by it. It walks faster with the push, and slower against it.
		static float WalkingScale(const glm::vec3& push, const glm::vec3& facing);
	};
}

#endif
