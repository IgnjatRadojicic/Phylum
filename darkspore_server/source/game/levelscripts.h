
#ifndef _GAME_LEVELSCRIPTS_HEADER
#define _GAME_LEVELSCRIPTS_HEADER

// Include
#include <sol/sol.hpp>

#include <cstdint>
#include <functional>
#include <string>

// Game
namespace Game {
	// LevelScripts
	// The scripts that a level's triggers name, such as nTutorial_OverdriveUnlock.main.
	class LevelScripts {
		public:
			using Report = std::function<void(const std::string& text)>;

			LevelScripts(sol::state& state, Report report);

			void Load();

			bool Has(const std::string& name) const;
			// The trigger's marker and the hero who set it off. False if the script failed.
			bool Run(const std::string& name, uint32_t trigger, uint32_t hero);

		private:
			sol::main_protected_function Find(const std::string& name) const;

			sol::state& mState;
			Report mReport;
	};
}

#endif
