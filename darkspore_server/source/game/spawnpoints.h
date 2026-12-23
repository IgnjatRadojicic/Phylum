#ifndef _GAME_SPAWNPOINTS_HEADER
#define _GAME_SPAWNPOINTS_HEADER

// Include
#include "enemyroster.h"
#include "triggerarea.h"

#include <glm/glm.hpp>

#include <optional>
#include <string_view>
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
			};

			// A marker set's name says which section its points are in ("zelems_1_AI_WandererB").
			void Add(std::string_view markerSet, Kind kind, const glm::vec3& position);
			// Gives points that say none the section they are in.
			void FillSections();

			// Leaves out the points in an area, which something else fills with enemies.
			void RemoveWithin(const TriggerArea& area);

			// The section of the nearest wanderer point that says one. Any when none does.
			EnemyRoster::Section SectionAt(const glm::vec3& position) const;

			// The points within reach, nearest first, which are then used up. Spike points close together are
			// one fight: the nearest uses up the others.
			std::vector<Point> Take(const glm::vec3& hero, float radius);

			// Those not used up.
			size_t Count() const { return mPoints.size(); }

			static std::optional<EnemyRoster::Section> SectionOf(std::string_view markerSet);

		private:
			std::vector<Point> mPoints;
			std::vector<Point> mSectionMarks; // The wanderer points that say one, kept once they are used up
	};
}

#endif
