
#ifndef _GAME_SCRIPTCHECK_HEADER
#define _GAME_SCRIPTCHECK_HEADER

// Include
#include <filesystem>
#include <string>

// Game
namespace Game {
	// ScriptCheck
	// Loads every game ability script without a game client, and writes what happened to a report.
	class ScriptCheck {
		public:
			// part is "flight", "modifiers" or "abilities", which can run side by side in folders of
			// their own; empty runs those three. Only "threat" has enemies that think.
			static void WriteReport(const std::filesystem::path& reportPath, const std::string& part);

			// Casts every hero's abilities in real time (minutes), see HeroAbilitySweep.
			static void WriteHeroReport(const std::filesystem::path& reportPath, const std::string& classFilter);
			// What the items of one hero do, in numbers, see ItemMeasures.
			static void WriteItemTrace(const std::filesystem::path& tracePath, const std::string& className);
	};
}

#endif
