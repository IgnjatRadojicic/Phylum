
#ifndef _GAME_ARENASCORE_HEADER
#define _GAME_ARENASCORE_HEADER

// Include
#include <array>
#include <cstdint>
#include <optional>
#include <span>

// Game
namespace Game {
	// ArenaScore
	// Who wins a round of a PvP match, and who the match: the first team with two rounds. The rules are Darkspin's, and the
	// length of a round stands in EA's tuning file.
	class ArenaScore {
		public:
			static constexpr uint64_t roundLength = 600'000; // Milliseconds; LabsTuning 0xEB1220AB, in seconds
			static constexpr uint32_t roundsToWin = 2;

			enum class Team : uint8_t { First = 1, Second = 2 };

			// One player's three heroes. Someone who left still counts, with nobody alive: leaving must not help their team.
			struct Squad {
				Team team = Team::First;
				uint32_t living = 0;
				float health = 0.f;
				float mostHealth = 0.f;
			};

			// Nobody while both teams have a living hero. If the last of both die together, `coin` decides.
			static std::optional<Team> FindSurvivor(std::span<const Squad> squads, Team coin);
			// When the time is up: more living heroes, then the larger share of health, then `coin`.
			static Team JudgeByTime(std::span<const Squad> squads, Team coin);

			// Does nothing once the match is won.
			void EndRound(Team winner);
			// All of it have left: the match goes to the other team.
			void GiveUp(Team team);

			uint32_t GetWins(Team team) const;
			// Counted from 0.
			uint32_t GetRound() const;
			std::optional<Team> GetWinner() const;
			std::optional<Team> GetLastWinner() const { return mLastWinner; } // Of the last round

		private:
			struct Sum {
				uint32_t living = 0;
				float health = 0.f;
				float mostHealth = 0.f;
			};

			static std::array<Sum, 2> SumUp(std::span<const Squad> squads);

			std::array<uint32_t, 2> mWins {};
			std::optional<Team> mLastWinner;
	};
}

#endif
