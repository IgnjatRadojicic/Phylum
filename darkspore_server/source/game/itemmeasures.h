
#ifndef _GAME_ITEM_MEASURES_HEADER
#define _GAME_ITEM_MEASURES_HEADER

// Include
#include <string>

// Game
namespace Game {
	class Instance;
	class Lua;

	// Casts one hero's squad ability with each of its two items and without, in scenes that show what the items change: enemies at many
	// distances, buffs and debuffs to take, blows in both directions, deaths nearby. Everything goes into the trace with who stood where,
	// so that the numbers can be read off and compared (--check-items, in real time, a quarter of a minute for each hero).
	class ItemMeasures {
		public:
			static void Run(Instance& game, Lua& lua, const std::string& className);
	};
}

#endif
