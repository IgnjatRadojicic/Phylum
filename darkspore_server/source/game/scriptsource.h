
#ifndef _GAME_SCRIPTSOURCE_HEADER
#define _GAME_SCRIPTSOURCE_HEADER

// Include
#include <filesystem>
#include <string>
#include <vector>

// Game
namespace Game {
	// ScriptSource
	// Reads the game's compiled Lua scripts. The game was built for 32 bit with float numbers,
	// so its bytecode has to be converted before this build of Lua can load it.
	class ScriptSource {
		public:
			static std::string Read(const std::filesystem::path& path);

			// The .lua files in a folder, by name without regard to case. Load scripts in this order: some
			// set the same global (crystal_thorns.lua and modifier_thorns.lua both set nModifier_Thorns),
			// so the last one loaded wins, and a folder's own order differs between file systems.
			static std::vector<std::filesystem::path> List(const std::filesystem::path& folder);

			static bool IsGameBytecode(const std::string& data);
			static std::string ConvertBytecode(const std::string& data);
	};
}

#endif
