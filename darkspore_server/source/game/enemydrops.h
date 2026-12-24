
#ifndef _GAME_ENEMYDROPS_HEADER
#define _GAME_ENEMYDROPS_HEADER

// Include
#include <cstdint>
#include <memory>
#include <vector>

// Game
namespace Game {
	class Instance;
	class Object;
	using ObjectPtr = std::shared_ptr<Object>;

	// EnemyDrops
	// Dead enemies whose things are still to fall, a moment after the death as their data says.
	class EnemyDrops {
		public:
			explicit EnemyDrops(Instance& game);

			// DropTypes put together, 0 for one that gives nothing.
			static uint32_t TypesFrom(const Object& enemy);

			void EnemyDied(const ObjectPtr& enemy);
			void Update();

		private:
			struct Pending {
				ObjectPtr enemy; // Kept: one that explodes is taken out of the level at once
				uint32_t killer = 0;
				uint32_t types = 0; // DropType bits
				uint64_t at = 0;
			};

			Instance& mGame;
			std::vector<Pending> mPending;
	};
}

#endif
