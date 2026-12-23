#ifndef _GAME_ORBDROPS_HEADER
#define _GAME_ORBDROPS_HEADER

// Include
#include "leveltrigger.h"
#include "orbrules.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

// Game
namespace Game {
	class Instance;
	class Object;

	// OrbDrops
	// The health and mana orbs of a level (the players' texts call them capsules), and the one that brings
	// a hero back: what drops them, where they land, and what picking one up gives (docs/director.md).
	class OrbDrops {
		public:
			explicit OrbDrops(Instance& game);

			// As many as the object is worth.
			void Drop(const Object& source);

			// A dead enemy drops its orbs when its data says.
			void EnemyDied(const Object& enemy);
			void HeroDied();

			// One object of a noun beside the source, to be clicked (0x9cc1f0).
			void DropObject(uint32_t noun, const Object& source);

			// Drops what is due, and lets heroes pick up what lies there.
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
			struct PendingDrop {
				uint32_t object = 0;
				uint64_t at = 0;
			};

			OrbKind ChooseKind();
			void Throw(OrbKind kind, const glm::vec3& from, const glm::vec3& to);
			void Toss(const std::shared_ptr<Object>& object, const glm::vec3& from, const glm::vec3& to);
			std::optional<glm::vec3> GroundAt(const glm::vec3& point) const;

			// To every living hero of everyone near. False when nobody lacks any.
			bool Give(OrbKind kind, const glm::vec3& position);

		private:
			Instance& mGame;
			ResurrectOrbs mResurrectOrbs;
			std::vector<LyingOrb> mOrbs; // Those picked up by touch
			std::vector<PendingDrop> mPending;
	};
}

#endif
