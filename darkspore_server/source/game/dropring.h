#ifndef _GAME_DROPRING_HEADER
#define _GAME_DROPRING_HEADER

// Include
#include <glm/glm.hpp>

#include <functional>
#include <optional>
#include <vector>

// Game
namespace Game {
	// DropRing
	// Where the things something drops land (Darkspore.exe 0x9ca360, 0x9cbde0): around it in no order,
	// and further out once a ring is full.
	class DropRing {
		public:
			// The ground at a point, or nothing where a thing cannot lie.
			using GroundAt = std::function<std::optional<glm::vec3>(const glm::vec3& point)>;

			// From 0 up to 1.
			using Roll = std::function<float()>;

			// footprint is the radius of what drops them.
			DropRing(const glm::vec3& center, float footprint, Roll roll);

			// The next free spot. The middle once no ring has one left.
			glm::vec3 Next(const GroundAt& groundAt);

		private:
			bool WidenRing();

		private:
			Roll mRoll;
			glm::vec3 mCenter {};
			float mRadius = 0.f;
			float mTurn = 0.f;
			float mStep = 0.f;
			int mRings = 0;
			std::vector<int> mPlaces; // Of the ring now, those left
	};
}

#endif
