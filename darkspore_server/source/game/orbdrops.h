#ifndef _GAME_ORBDROPS_HEADER
#define _GAME_ORBDROPS_HEADER

// Include
#include "leveltrigger.h"
#include "orbrules.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <memory>
#include <vector>

// Game
namespace Game {
	class DropThrower;
	class Instance;
	class Level;
	class Object;

	// OrbDrops
	// The health and mana orbs of a level (the players' texts call them capsules), and the one that brings
	// a hero back: what drops them, where they land, and what picking one up gives (docs/director.md).
	class OrbDrops {
		public:
			explicit OrbDrops(Instance& game);

			// As many as the object is worth.
			void Drop(const Object& source);

			// Counts for the orb that brings a hero back.
			void EnemyDied(const Object& enemy);
			void HeroDied();

			// One object of a noun beside the source, to be clicked (0x9cc1f0).
			void DropObject(uint32_t noun, const Object& source);

			// The orbs that lie in the level from the start. Only the tutorial has any.
			void Place(const Level& level);

			// Lets heroes pick up what lies there.
			void Update();

			// Brings one dead hero of each player back.
			void Resurrect(const Object& orb);

		private:
			struct LyingOrb {
				uint32_t object = 0;
				OrbKind kind = OrbKind::Health;
				uint64_t landsAt = 0;
				LevelTrigger trigger;
			};
			OrbKind ChooseKind();
			void Throw(OrbKind kind, const glm::vec3& from, DropThrower& thrower);

			// To every living hero of everyone near. False when nobody lacks any.
			bool Give(OrbKind kind, const glm::vec3& position);

		private:
			Instance& mGame;
			ResurrectOrbs mResurrectOrbs;
			std::vector<LyingOrb> mOrbs; // Those picked up by touch
	};
}

#endif
