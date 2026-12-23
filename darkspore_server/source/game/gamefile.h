
#ifndef _GAME_GAMEFILE_HEADER
#define _GAME_GAMEFILE_HEADER

// Include
#include <filesystem>

// Game
namespace Game {
	// GameFile
	// Finds the game's data files whatever the case of their names. The game was made for Windows, so
	// its scripts and levels ask for "Lua!Vector.lua" or "zelems_1.level" while the files are called
	// lua/Vector.lua and zelems_1.Level.xml, which are different names on Linux.
	class GameFile {
		public:
			// The path as it is on disk, or an empty path if there is no such file.
			static std::filesystem::path Find(const std::filesystem::path& path);
	};
}

#endif
