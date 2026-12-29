
#ifndef _SPORENET_LEADERBOARD_HEADER
#define _SPORENET_LEADERBOARD_HEADER

// Include
#include "playerstats.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// SporeNet
namespace SporeNet {
	// LeaderboardEntry
	struct LeaderboardEntry {
		int64_t id = 0;
		std::string name;
		uint32_t progression = 0; // Levels done, 1 after 1-1
		uint32_t starLevel = 0;
		uint32_t xp = 0;
		PlayerStats stats;
	};

	// Leaderboard
	// The "Stats" tab of the game's own page (leaderboards.html in Data/Web.package). The page reads the names of the
	// columns from the first <stats>, then for each player a <stats> with one element per column in that same order, and
	// it stops without a <count>.
	class Leaderboard {
		public:
			explicit Leaderboard(std::vector<LeaderboardEntry> players);

			// `sortBy` is the page's word for the column (its sorttypemap), and one with pvp_ asks for the arena's columns.
			// With `centeredOn` the list begins so that this player stands in its middle.
			void Write(pugi::xml_node& response, std::string_view sortBy, uint32_t start, uint32_t count, int64_t centeredOn = 0) const;

		private:
			std::vector<LeaderboardEntry> mPlayers;
	};
}

#endif
