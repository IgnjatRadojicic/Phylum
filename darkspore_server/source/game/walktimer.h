#ifndef _GAME_WALKTIMER_HEADER
#define _GAME_WALKTIMER_HEADER

// Include
#include <glm/glm.hpp>

#include <optional>
#include <vector>

// Game
namespace Game {
	// The client walks an object at its move speed. This follows that walk from corner to corner, so
	// the server knows where the object is, how far it still has to go and which corner comes next.
	class WalkTimer {
		public:
			// No speed means the walk cannot be timed, so it counts as there.
			void Start(const glm::vec3& from, const std::vector<glm::vec3>& corners, float speed);
			// A slow or a haste on the way.
			void SetSpeed(float speed);
			void Advance(float seconds);
			void Clear();
			// On from here to the corner it was walking to: it had to step off its line.
			void SetAside(const glm::vec3& place);
			// It walks no further than this place.
			void EndAt(const glm::vec3& place);

			// Ground distance still to walk.
			float GetDistanceLeft() const;
			bool IsWalking() const;
			glm::vec3 GetPosition() const;
			glm::vec3 GetGoal() const;
			// The way it goes now, with a length of 1. No length when it stands.
			glm::vec3 GetDirection() const;
			glm::vec3 GetVelocity() const { return GetDirection() * mSpeed; }

			// The corner to walk to now, once for each. It comes a moment before the one in front of it is
			// reached, so the message is there in time and the client does not stop at the corner.
			std::optional<glm::vec3> TakeNextCorner();

		private:
			// The corner in front.
			size_t GetNextCorner() const;

		private:
			std::vector<glm::vec3> mCorners;
			// Ground distance from the start to each corner.
			std::vector<float> mDistances;
			float mWalked = 0;
			float mSpeed = 0;
			size_t mTaken = 0;
	};

	// The walk that ends within `stop` of the goal, as the client stops a walk at its stop distance.
	// A way can end short of the goal by itself, at the edge of an obelisk, and that counts towards the
	// distance. Empty when the start is within the distance already.
	std::vector<glm::vec3> StopShort(const glm::vec3& from, std::vector<glm::vec3> corners, const glm::vec3& goal, float stop);
}

#endif
