#ifndef _GAME_NAVLAYER_HEADER
#define _GAME_NAVLAYER_HEADER

// Include
#include <glm/glm.hpp>

#include <cstdint>
#include <limits>
#include <optional>
#include <vector>

// Game
namespace Game {
	// NavLayer
	// The ground one size of creature can walk on: convex polygons that know their neighbours. Polygons
	// that are linked to each other make an island; no walk leads from one island to another.
	class NavLayer {
		public:
			static constexpr uint32_t none = std::numeric_limits<uint32_t>::max();
			static constexpr float anywhere = std::numeric_limits<float>::max();

			struct Corner {
				glm::vec3 position {};
				// The polygon across the edge from this corner to the next, or none.
				uint32_t neighbour = none;
			};
			using Polygon = std::vector<Corner>;

			// A point on the ground.
			struct Spot {
				glm::vec3 position {};
				uint32_t polygon = none;
				uint32_t island = 0;
			};

			// From one polygon into its neighbour.
			struct Passage {
				uint32_t from = none;
				uint32_t to = none;
				bool operator==(const Passage&) const = default;
			};

			NavLayer(std::vector<Polygon> polygons, float radius);

			// The widest creature that fits everywhere on this layer.
			float GetRadius() const;

			// The ground nearest to a point, if there is any within reach. On one island only when asked.
			std::optional<Spot> Nearest(const glm::vec3& point, float reach = anywhere, std::optional<uint32_t> island = {}) const;

			// Straight along the ground toward a point: there, or where the ground ends on the way.
			glm::vec3 Probe(const Spot& from, const glm::vec3& to) const;
			// Whether that gets to this place on the ground, and not to a floor above or below it.
			bool IsStraight(const Spot& from, const glm::vec3& to) const;

			// The corners of the shortest walk, ending at the goal or, when it lies off the island, at
			// the ground nearest to it. Empty when there is no ground.
			std::vector<glm::vec3> FindPath(const glm::vec3& from, const glm::vec3& to) const;
			// The same without these passages. Empty when no other way is left.
			std::vector<glm::vec3> FindPathWithout(const std::vector<Passage>& shut, const glm::vec3& from, const glm::vec3& to) const;
			// Of the passages such a walk goes through, the one nearest to a point.
			std::optional<Passage> NearestPassage(const std::vector<Passage>& shut, const glm::vec3& from, const glm::vec3& to, const glm::vec3& point) const;

		private:
			struct Circle {
				glm::vec3 center {};
				float radius = 0;
			};

			struct Portal {
				glm::vec3 left {};
				glm::vec3 right {};
			};

			// Straight from the spot to a point. Gives where it crosses from polygon to polygon and where
			// it ends, and whether it got there.
			bool Trace(const Spot& from, const glm::vec3& to, std::vector<glm::vec3>& crossings) const;
			// The polygons of the shortest walk. Only the last of them when none is open.
			std::vector<uint32_t> FindCorridor(const Spot& from, const Spot& to, const std::vector<Passage>& shut = {}) const;
			// The edge that leads from one polygon into its neighbour.
			Portal PortalOf(const Passage& passage) const;
			std::vector<glm::vec3> PullTight(const Spot& from, const Spot& to, const std::vector<uint32_t>& corridor) const;
			std::vector<glm::vec3> WalkCorners(const Spot& from, const std::vector<glm::vec3>& corners) const;
			// A straight walk over a slope gets a point wherever the ground bends away from the line.
			void AddLeg(const glm::vec3& from, const glm::vec3& to, std::vector<glm::vec3>& path) const;

			glm::vec3 ClosestPoint(const Polygon& polygon, const glm::vec3& point) const;
			void FindIslands();

		private:
			std::vector<Polygon> mPolygons;
			std::vector<Circle> mCircles;
			std::vector<uint32_t> mIslands;
			float mRadius = 0;
	};
}

#endif
