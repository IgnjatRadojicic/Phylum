#ifndef _GAME_DETOUR_HEADER
#define _GAME_DETOUR_HEADER

// Include
#include "navlayer.h"
#include "obstacles.h"

#include <cstdint>
#include <optional>
#include <vector>

// Game
namespace Game {
	// Detour
	// The shortest way round the obstacles that stand in a walk. It goes by the corners of the walk and
	// those of the obstacles in its way; a leg that meets another obstacle brings in that one's corners.
	class Detour {
		public:
			Detour(const NavLayer& layer, const Obstacles& obstacles, const glm::vec3& from, float radius, const std::vector<glm::vec3>& route);

			// The corners of the walk. Nothing when the obstacles leave no gap.
			std::optional<std::vector<glm::vec3>> Find();

		private:
			enum class Leg : uint8_t { Unknown, Open, Blocked };

			struct Place {
				glm::vec3 position {};
				// Nearest to it, where a line across the map starts from.
				NavLayer::Spot ground;
			};

			struct Obstacle {
				uint32_t id = 0;
				// Of the walk where it met this obstacle.
				float height = 0;
			};

			void AddPlace(const glm::vec3& position, const NavLayer::Spot& ground);
			void AddCornersOf(const Obstacle& obstacle);

			// Notes an obstacle met on the way between two points.
			void Meet(const Obstacles::Contact& contact, const glm::vec3& from, const glm::vec3& to);

			bool IsOpen(size_t from, size_t to);
			bool Test(size_t from, size_t to);
			// Among the places known so far.
			std::optional<std::vector<glm::vec3>> FindShortest();

		private:
			const NavLayer& mLayer;
			const Obstacles& mObstacles;
			float mRadius = 0;

			// First the start, then the route up to its goal, then the corners of obstacles.
			std::vector<Place> mPlaces;
			size_t mGoal = 0;
			// From each place to each, tested once.
			std::vector<std::vector<Leg>> mLegs;
			std::vector<Obstacle> mInTheWay;
	};
}

#endif
