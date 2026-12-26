#ifndef _GAME_BOT_SWEEP_HEADER
#define _GAME_BOT_SWEEP_HEADER

// Include
#include <cstddef>
#include <filesystem>

// Game
namespace Game {
	// BotSweep
	// Lets hard bots play every hero against each other on a PvP map, without any client, and writes what each hero did: how often
	// it cast, how often it hit, and the longest time it stood there doing nothing although it could have (--check-bots). It
	// runs in real time, some 15 seconds for each two heroes, so several servers can share the work.
	class BotSweep {
		public:
			// This server takes the matches number `share`, `share + of`, `share + 2 * of` and so on.
			static void WriteReport(const std::filesystem::path& reportPath, size_t share, size_t of);

			// So many matches at the same time, each on a thread of its own as in a real server (--check-levels). Takes less than a
			// minute. It is worth the most in a build that looks for data shared between threads (-fsanitize=thread). A match has its
			// number's heroes and dice, whatever runs beside it: what goes wrong in one can be tried alone, as "1/9".
			static void WriteSideBySide(const std::filesystem::path& reportPath, size_t matches, size_t first);
	};
}

#endif
