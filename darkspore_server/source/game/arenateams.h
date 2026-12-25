
#ifndef _GAME_ARENATEAMS_HEADER
#define _GAME_ARENATEAMS_HEADER

// Include
#include "arenascore.h"

#include <map>
#include <optional>
#include <string>
#include <vector>

// Game
namespace Game {
	// ArenaTeams
	// Who plays against whom in a PvP match that a party made for itself. Its leader's game names up to two players for each
	// team, in the attributes `CustomTeam11`, `CustomTeam12`, `CustomTeam21` and `CustomTeam22`.
	class ArenaTeams {
		public:
			using Team = ArenaScore::Team;

			// Nothing unless each of these players is in exactly one team, nobody else is, and both teams have somebody.
			static std::optional<ArenaTeams> Read(const std::map<std::string, std::string>& attributes, const std::vector<int64_t>& players);

			std::optional<Team> GetTeam(int64_t userId) const;
			// All players, those who have left too.
			size_t GetSize() const { return mTeams.size(); }
			// 0 or 1: the first or second of their team.
			uint32_t GetPlaceInTeam(int64_t userId) const;

		private:
			std::map<int64_t, Team> mTeams;
	};
}

#endif
