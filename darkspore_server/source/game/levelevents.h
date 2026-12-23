#ifndef _GAME_LEVELEVENTS_HEADER
#define _GAME_LEVELEVENTS_HEADER

// Include
#include <cstdint>
#include <functional>
#include <string_view>
#include <unordered_map>
#include <vector>

// Game
namespace Game {
	// LevelEvents
	// The events of one level, such as "horde triggered". A trigger announces one by name, and
	// everything that listens to it acts: doors close, spawners join in, teleporters switch on.
	class LevelEvents {
		public:
			void Listen(std::string_view event, std::function<void()> listener);
			void Announce(std::string_view event) const;

		private:
			std::unordered_map<uint32_t, std::vector<std::function<void()>>> mListeners;
	};
}

#endif
