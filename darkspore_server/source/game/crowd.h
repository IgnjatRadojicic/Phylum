#ifndef _GAME_CROWD_HEADER
#define _GAME_CROWD_HEADER

// Include
#include <glm/glm.hpp>

#include <vector>

// Game
namespace Game {
	// Walking creatures keep each other off: the bodies of two never come closer than their radii. In the client
	// the walking library pushes them apart (0xa36060, set up at 0x9e7620). How it turns the pushes into steps is not
	// known, so this is our own way to the same end.
	class Crowd {
		public:
			struct Body {
				glm::vec2 position {};
				float radius = 0;
			};

			explicit Crowd(std::vector<Body> bodies);

			// Where a step toward `to` ends: there, beside whoever is in the way when that still leads on, or at `from`.
			// Those that touch already may part but come no closer.
			glm::vec2 Step(const glm::vec2& from, const glm::vec2& to, float radius) const;

		private:
			bool HasRoom(const glm::vec2& from, const glm::vec2& at, float radius) const;

		private:
			std::vector<Body> mBodies;
	};
}

#endif
