
#ifndef _GAME_SELFCHECK_HEADER
#define _GAME_SELFCHECK_HEADER

// Include
#include "predefined.h"
#include "suspicions.h"

#include <cstdint>
#include <vector>

// Game
namespace Game {
	class Instance;

	// SelfCheck
	// Looks for faults that raise no error, such as an enemy no search finds, and writes each to the
	// trace as WRONG (docs/devcommands.md). Runs only with DEV_COMMANDS on.
	class SelfCheck {
		public:
			explicit SelfCheck(Instance& game);

			void Update();

		private:
			void Look(const ObjectPtr& object, std::vector<Suspicion>& seen) const;
			void LookAtCreature(const ObjectPtr& creature, std::vector<Suspicion>& seen) const;
			bool IsFound(const ObjectPtr& object) const;
			bool IsOffTheGround(const Object& creature) const;
			void Tell(const Suspicion& suspicion) const;

		private:
			Instance& mGame;
			Suspicions mSuspicions;
			uint64_t mNextLook = 0;
	};
}

#endif
