
#ifndef _GAME_ABSENTPLAYERS_HEADER
#define _GAME_ABSENTPLAYERS_HEADER

// Include
#include "player.h"

#include <array>
#include <cstdint>
#include <map>
#include <vector>

// Game
namespace Game {
	// AbsentPlayers
	// Players whose connection broke in the middle of a level. Their heroes are gone from it, and who comes back goes on
	// with the same record (crystals, overdrive, DNA) and with heroes in the state they were in.
	class AbsentPlayers {
		public:
			// While their heroes are still there.
			void Keep(const PlayerPtr& player);
			// Null for one who is not kept.
			PlayerPtr Get(int64_t userId) const;
			std::vector<int64_t> GetUsers() const;
			void Forget(int64_t userId);

			// New heroes of the same squad, as hurt as the old ones were. Gives which of them is on the field.
			uint32_t Restore(int64_t userId) const;

		private:
			struct Hero {
				float health = 0.f;
				float mana = 0.f;
			};

			struct Absent {
				PlayerPtr player;
				std::array<Hero, 3> heroes;
				uint32_t deployed = 0;
			};

			std::map<int64_t, Absent> mAbsent;
	};
}

#endif
