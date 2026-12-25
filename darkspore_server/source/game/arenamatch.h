
#ifndef _GAME_ARENAMATCH_HEADER
#define _GAME_ARENAMATCH_HEADER

// Include
#include "arenascore.h"
#include "arenastarts.h"
#include "arenateams.h"

#include <cstdint>
#include <functional>
#include <string>

// Game
namespace Game {
	class Level;

	// ArenaMatch
	// What a PvP match has besides a mission: a map of its own, two teams and their score.
	class ArenaMatch {
		public:
			// `choose` gives a number below the one it is asked with, and settles the map.
			ArenaMatch(ArenaTeams teams, const std::function<size_t(size_t)>& choose);

			const std::string& GetLevelName() const { return mLevelName; }
			const ArenaTeams& GetTeams() const { return mTeams; }
			ArenaScore& GetScore() { return mScore; }

			// The start places of its map.
			void ReadStarts(const Level& level);
			std::optional<ArenaStarts::Place> GetStart(ArenaStarts::Part part, int64_t userId) const;

		private:
			ArenaTeams mTeams;
			ArenaStarts mStarts;
			ArenaScore mScore;
			std::string mLevelName;
	};
}

#endif
