#ifndef _GAME_NAVIGATION_HEADER
#define _GAME_NAVIGATION_HEADER

// Include
#include "navmesh.h"
#include "obstacles.h"

#include <optional>
#include <string>
#include <vector>

// Game
namespace Game {
	// Navigation
	// Answers where a creature can stand and walk in the level, from the level's walking map and the
	// obstacles that stand on it. In a level without a map every point is good ground.
	class Navigation {
		public:
			// Who asks: where it stands and how wide it is.
			struct Walker {
				glm::vec3 position {};
				float radius = 0;
			};

			Navigation() = default;
			explicit Navigation(NavMesh mesh);

			bool Load(const std::string& levelName);

			void SetObstacle(uint32_t id, const Obstacles::Box& box);
			void RemoveObstacle(uint32_t id);

			// The ground nearest to a point, for a creature of this radius or for no one in particular.
			glm::vec3 Closest(const glm::vec3& point, std::optional<float> radius = {}) const;
			// The nearest the walker can get to a point.
			glm::vec3 ClosestReachable(const Walker& walker, const glm::vec3& point) const;

			// Whether a point is ground the walker can get to (Darkspore.exe 0xa0a450), and the same
			// with less room for the point's height (0xa0a4d0).
			bool IsReachable(const Walker& walker, const glm::vec3& point) const;
			bool IsReachableExact(const Walker& walker, const glm::vec3& point) const;

			// Straight along the ground toward a point: there, or where the ground ends (0x9e8f70).
			glm::vec3 Slide(const Walker& walker, const glm::vec3& to) const;
			// The last spot toward a point that the walker can get to, round corners too (0x9e8e60).
			glm::vec3 Roll(const Walker& walker, const glm::vec3& to) const;

			// The corners of the walk to a point, or to the nearest the walker can get to it.
			std::vector<glm::vec3> Route(const Walker& walker, const glm::vec3& to) const;

		private:
			// The ground nearest to a point that no obstacle stands on. On one island only when asked.
			std::optional<NavLayer::Spot> FreeGround(const NavLayer& layer, const glm::vec3& point, float radius, std::optional<uint32_t> island = {}) const;
			// The same walk around the obstacles in its way, if need be with a tight squeeze.
			std::optional<std::vector<glm::vec3>> Around(const NavLayer& layer, const Walker& walker, const std::vector<glm::vec3>& route) const;
			// The same walk up to the first obstacle.
			std::vector<glm::vec3> UpToObstacle(const Walker& walker, const std::vector<glm::vec3>& route) const;
			// Another walk to the same place, for one that is held up here.
			std::optional<std::vector<glm::vec3>> LongWay(const NavLayer& layer, const Walker& walker, const glm::vec3& goal, glm::vec3 heldAt) const;
			bool IsReachable(const Walker& walker, const glm::vec3& point, float below, float above) const;

		private:
			std::optional<NavMesh> mMesh;
			Obstacles mObstacles;
	};
}

#endif
