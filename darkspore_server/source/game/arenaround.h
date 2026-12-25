
#ifndef _GAME_ARENAROUND_HEADER
#define _GAME_ARENAROUND_HEADER

// Include
#include "arenascore.h"

#include <cstdint>
#include <optional>
#include <span>

// Game
namespace Game {
	// ArenaRound
	// The way of each round of a PvP match: the teams wait, fight, and see who won. Times are in milliseconds. How long they
	// wait and look is Darkspin's.
	class ArenaRound {
		public:
			enum class Event : uint8_t {
				Fight,       // Put the teams near each other
				Over,        // Somebody has won the round, and the score counts it
				NextRound,   // To the lobby
				ShowResults, // The match is decided
			};

			static constexpr uint64_t countdown = 9'170;
			static constexpr uint64_t restAfterRound = 5'000;
			static constexpr uint64_t restAfterMatch = 10'000;

			// Everybody is in the level.
			void Begin(uint64_t now);

			// Each event once. `coin` decides a round that nobody has won.
			std::optional<Event> Update(uint64_t now, std::span<const ArenaScore::Squad> squads, ArenaScore::Team coin, ArenaScore& score);

			// Nobody can be hurt before it, nor after.
			bool IsFighting() const { return mPhase == Phase::Fight; }
			// Of all rounds that are over
			uint64_t GetTimeFought() const { return mTimeFought; }

		private:
			enum class Phase : uint8_t { None, Countdown, Fight, Rest };

			Phase mPhase = Phase::None;
			uint64_t mEnd = 0; // Of this phase
			uint64_t mTimeFought = 0;
	};
}

#endif
