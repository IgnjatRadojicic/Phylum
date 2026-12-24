#ifndef _GAME_SPAWNPOINTS_HEADER
#define _GAME_SPAWNPOINTS_HEADER

// Include
#include "enemyroster.h"

#include <glm/glm.hpp>

#include <string>
#include <vector>

// Game
namespace Game {
	// SpawnPoints
	// The places where the director may put enemies. Each counts once, when a hero first comes near.
	class SpawnPoints {
		public:
			enum class Kind { Wanderer, Spike };

			struct Point {
				glm::vec3 position {};
				Kind kind = Kind::Wanderer;
				EnemyRoster::Section section = EnemyRoster::Section::Any;
				float radius = 0.f;
				std::string markerSet; // The level's file it stands in
			};

			void Add(Point point);

			// Something else fills this area with enemies: a spike that touches it goes, and with it every point
			// of its marker set (0x9fd490).
			void RemoveSetsTouching(const glm::vec3& center, float radius);

			// The section of the nearest wanderer point. Any when there is none.
			EnemyRoster::Section SectionAt(const glm::vec3& position) const;

			// The points within reach, nearest first, which are then used up. Spike points close together are
			// one fight: the nearest uses up the others.
			std::vector<Point> Take(const glm::vec3& hero, float radius);

			// Those not used up.
			size_t Count() const { return mPoints.size(); }

		private:
			std::vector<Point> mPoints;
			std::vector<Point> mSectionMarks; // The wanderer points, kept once they are used up
	};
}

#endif
