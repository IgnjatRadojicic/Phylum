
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
				Over,        // Somebody has won the round, and the score counts it; or the match, as the others left
				NextRound,   // To the lobby
				ShowResults, // The match is decided
			};

			static constexpr uint64_t usualCountdown = 9'170;
			static constexpr uint64_t usualRest = 5'000;
			static constexpr uint64_t restAfterMatch = 10'000;

			explicit ArenaRound(uint64_t countdown = usualCountdown, uint64_t restAfterRound = usualRest) : mCountdown(countdown), mRestAfterRound(restAfterRound) {}

			// Everybody is in the level. If the match was given up on the way there, the results are next.
			void Begin(uint64_t now, const ArenaScore& score);

			// Each event once. `coin` decides a round that nobody has won.
			std::optional<Event> Update(uint64_t now, std::span<const ArenaScore::Squad> squads, ArenaScore::Team coin, ArenaScore& score);

			// For tests: this much of the fight is left. The client's clock does not follow.
			void EndFightIn(uint64_t now, uint64_t milliseconds);

			uint64_t GetCountdown() const { return mCountdown; }
			// Nobody can be hurt before it, nor after.
			bool IsFighting() const { return mPhase == Phase::Fight; }
			// Of this round's fight. The client's clock shows 600 seconds minus it (0x423120).
			uint64_t GetClock(uint64_t now) const;
			// Of all rounds that are over
			uint64_t GetTimeFought() const { return mTimeFought; }

		private:
			enum class Phase : uint8_t { None, Countdown, Fight, Rest };

			uint64_t mCountdown;
			uint64_t mRestAfterRound;
			Phase mPhase = Phase::None;
			uint64_t mEnd = 0; // Of this phase
			uint64_t mClock = 0; // Once the fight is over
			uint64_t mTimeFought = 0;
	};
}

#endif
