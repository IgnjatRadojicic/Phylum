
#ifndef _GAME_EXPERIENCE_HEADER
#define _GAME_EXPERIENCE_HEADER

// Include
#include "earnings.h"

#include <cstddef>
#include <cstdint>

// Game
namespace Game {
	class Instance;
	class Object;

	// Experience
	// What the players learn from the enemies of a planet. Theirs to keep once the planet is won.
	class Experience {
		public:
			explicit Experience(Instance& game);

			void EnemyDied(const Object& enemy);
			// The planet is won: into the accounts.
			void Keep(PlayerEarnings& earnings);

			// bonus is the hero's XPBoost.
			static uint32_t Worth(int32_t challenge, size_t players, float bonus);

		private:
			Instance& mGame;
			std::array<uint32_t, 4> mEarned {}; // By player
	};
}

#endif
