
#ifndef _GAME_SUSPICIONS_HEADER
#define _GAME_SUSPICIONS_HEADER

// Include
#include <cstdint>
#include <map>
#include <string_view>
#include <tuple>
#include <vector>

// Game
namespace Game {
	// Something that looks wrong about an object. Much of that is over a moment later, so it counts only
	// once it was seen this many times in a row.
	struct Suspicion {
		std::string_view rule;
		uint32_t object = 0;
		uint32_t looks = 1;
	};

	// Suspicions
	// Remembers what looked wrong before, and names each thing once, when it has lasted.
	class Suspicions {
		public:
			// Given everything that looks wrong now, returns what has just lasted long enough.
			std::vector<Suspicion> Confirm(const std::vector<Suspicion>& seen);

		private:
			using Key = std::tuple<std::string_view, uint32_t>;
			std::map<Key, uint32_t> mTimesInARow;
	};
}

#endif
