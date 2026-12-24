
#ifndef _GAME_FIGHTWATCH_HEADER
#define _GAME_FIGHTWATCH_HEADER

// Include
#include "player.h"

#include <cstdint>
#include <map>

// Game
namespace Game {
	class Instance;

	// FightWatch
	// Tells each hero how many enemies are after it. The client plays the fight music by that number (0x4e64d0), and
	// a hero someone is after walks at its class's combat speed (0x9e49d0) and poses once it is over (0x4d9710).
	// Only the server set these, so when is not in the client; an enemy counts here from the moment it fights.
	class FightWatch {
		public:
			explicit FightWatch(Instance& game);

			void Update(const std::map<int64_t, PlayerPtr>& players);

		private:
			Instance& mGame;
			uint64_t mNextUpdate = 0;
	};
}

#endif
