
#ifndef _GAME_ARENAMATCH_HEADER
#define _GAME_ARENAMATCH_HEADER

// Include
#include "arenaround.h"
#include "arenascore.h"
#include "arenatally.h"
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
			// On top of everybody's greatest health, summoned creatures' too, after all that multiplies it (0x9BFCE0; LabsTuning 0xAFA405AA).
			static constexpr float extraHealth = 1'000.f;

			// The client starts the film of the countdown when 5.17 are left (0x41BA00).
			static constexpr float countdownSeconds = static_cast<float>(ArenaRound::countdown) / 1000.f;

			// `choose` gives a number below the one it is asked with, and settles the map.
			ArenaMatch(ArenaTeams teams, const std::function<size_t(size_t)>& choose);

			const std::string& GetLevelName() const { return mLevelName; }
			const ArenaTeams& GetTeams() const { return mTeams; }
			const ArenaScore& GetScore() const { return mScore; }
			ArenaTally& GetTally() { return mTally; }
			const ArenaTally& GetTally() const { return mTally; }

			// Nobody is hurt on the waiting platforms, nor once a round is over.
			bool IsFighting() const { return mRound.IsFighting(); }
			uint64_t GetTimeFought() const { return mRound.GetTimeFought(); }
			uint64_t GetClock(uint64_t now) const { return mRound.GetClock(now); }
			void BeginRound(uint64_t now) { mRound.Begin(now, mScore); }
			void GiveUp(ArenaScore::Team team) { mScore.GiveUp(team); }
			std::optional<ArenaRound::Event> UpdateRound(uint64_t now, std::span<const ArenaScore::Squad> squads, ArenaScore::Team coin) {
				return mRound.Update(now, squads, coin, mScore);
			}

			// The start places of its map.
			void ReadStarts(const Level& level);
			std::optional<ArenaStarts::Place> GetStart(ArenaStarts::Part part, int64_t userId) const;

		private:
			ArenaTeams mTeams;
			ArenaStarts mStarts;
			ArenaScore mScore;
			ArenaRound mRound;
			ArenaTally mTally;
			std::string mLevelName;
	};
}

#endif
