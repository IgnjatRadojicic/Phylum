
#ifndef _GAME_OBJECTIVESCRIPTS_HEADER
#define _GAME_OBJECTIVESCRIPTS_HEADER

// Include
#include "objectives.h"

#ifndef SOL_ALL_SAFETIES_ON
#	define SOL_ALL_SAFETIES_ON 1
#endif
#include <sol/sol.hpp>

#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

// Game
namespace Game {
	// ObjectiveScripts
	// The game's objective scripts by name, ready for Objectives to run.
	class ObjectiveScripts {
		public:
			using Report = std::function<void(const std::string& error)>;

			explicit ObjectiveScripts(Report report);

			void Register(const std::string& name, sol::table definition);
			size_t Size() const;

			// Those of the names that have a script.
			std::vector<ObjectiveScript> Get(const std::vector<std::string>& names) const;

		private:
			ObjectiveScript Build(uint32_t id, const sol::table& definition) const;

		private:
			Report mReport;
			std::unordered_map<std::string, sol::table> mDefinitions;
	};
}

#endif
