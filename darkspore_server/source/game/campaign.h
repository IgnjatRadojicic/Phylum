
#ifndef _GAME_CAMPAIGN_HEADER
#define _GAME_CAMPAIGN_HEADER

// Include
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

// Game
namespace Game {
	// CampaignLevel
	// The films and the voice are hashes of their names, 0 for none.
	struct CampaignLevel {
		std::string name;
		uint32_t film = 0;        // On the way there from the ship
		uint32_t filmBetween = 0; // On the way there from another planet
		uint32_t filmAfter = 0;   // Once it is finished: the epilogue
		uint32_t voice = 0;       // What the ship says about it
	};

	// Campaign
	// The game's own list of levels (ChainLevels): the 24 planets, 1-1 to 6-4, in three rounds that get harder.
	// Level 0 is the tutorial, which the list leaves out.
	class Campaign {
		public:
			static constexpr uint32_t tutorial = 0;

			explicit Campaign(std::vector<CampaignLevel> levels);

			static const Campaign& Instance();
			static std::vector<CampaignLevel> Read(const std::filesystem::path& path);

			// Nothing for a level that is not there.
			const CampaignLevel* Get(uint32_t index) const;
			uint32_t GetLast() const;

			// Whether somebody who has finished so many levels may start this one: any before, or the next.
			static bool MayStart(uint32_t index, uint32_t finished) { return index == tutorial || index - 1 <= finished; }

			// The map for a level the players have finished: any of those they have been to, but not the one they come from.
			std::string DrawMap(uint32_t finished, std::string_view last, const std::function<size_t(size_t count)>& roll) const;

			// Whether that level on that map ends with the planet's boss, and not with a captain: on every fourth level,
			// from the one on where the story has the boss in the same round.
			bool HasPlanetBoss(uint32_t index, std::string_view map) const;

			// The film between two planets, for a player who sees the next one for the first time.
			uint32_t FilmAfter(uint32_t index) const;

		private:
			std::vector<CampaignLevel> mLevels;
	};
}

#endif
