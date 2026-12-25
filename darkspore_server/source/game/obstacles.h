#ifndef _GAME_OBSTACLES_HEADER
#define _GAME_OBSTACLES_HEADER

// Include
#include <glm/glm.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <unordered_map>
#include <vector>

// Game
namespace Game {
	// Obstacles
	// What stands on the ground and is not part of the walking map: breakables, obelisks, doors. Each is
	// an upright box that a creature keeps its own radius away from.
	class Obstacles {
		public:
			struct Box {
				glm::vec3 position {};
				// Corners before the turn, around the position.
				glm::vec3 min {};
				glm::vec3 max {};
				// Around the vertical, in radians.
				float turn = 0;
			};

			struct Contact {
				uint32_t id = 0;
				// How far along the way it is met, from 0 to 1.
				float fraction = 1;
			};

			void Set(uint32_t id, const Box& box);
			void Remove(uint32_t id);
			bool IsEmpty() const;

			// The first obstacle in the way of a straight walk. One that the walk starts or ends closer to
			// than the walker's radius is only in the way where it is come closer to still. One that the walk
			// ends inside is always in the way, one that it starts inside never.
			std::optional<Contact> FirstContact(const glm::vec3& from, const glm::vec3& to, float radius) const;

			// The point itself, or the nearest one that keeps the radius away from the box it lies in.
			glm::vec3 PushOut(const glm::vec3& point, float radius) const;

			// Out of the box the point lies in by each of its sides, the shortest way first. Empty when it lies in none.
			std::vector<glm::vec3> WaysOut(const glm::vec3& point, float radius) const;

			// The four corners to walk around an obstacle by, at the height of the walk: many are sunk into the ground.
			std::array<glm::vec3, 4> CornersAround(uint32_t id, float radius, float height) const;

		private:
			// A box with what every question about it needs, worked out once.
			struct Placed : Box {
				explicit Placed(const Box& box);

				glm::vec2 ToBox(const glm::vec3& point) const;
				glm::vec3 FromBox(const glm::vec2& point, float height) const;
				// Whether a straight way stays so far off that it cannot come this close to the box.
				bool IsFarFrom(const glm::vec3& from, const glm::vec3& to, float distance) const;

				glm::vec2 facing {};
				// From the position to the farthest corner.
				float reach = 0;
			};

			std::unordered_map<uint32_t, Placed> mBoxes;
	};
}

#endif
