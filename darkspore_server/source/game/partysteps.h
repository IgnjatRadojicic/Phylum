
#ifndef _GAME_PARTYSTEPS_HEADER
#define _GAME_PARTYSTEPS_HEADER

// Include
#include "countdown.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

// Game
namespace Game {
	// PartySteps
	// What the players of a match do together on the way into a level. Each reaches a step in their own time, and the
	// match goes on once the last of them has. Players are given by their place, and all of them as bits.
	class PartySteps {
		public:
			enum class Step : uint8_t {
				Connected,
				SquadChosen,
				LevelLoaded,
				// Reads the level's messages. Before that, what is sent would be lost.
				InLevel,

				Count
			};

			// Not counted, and false, for a step the match is not at: a changed game could send any. The squad may be chosen
			// while others still connect: that game does not send it again. Their time for it begins when all are connected.
			bool Reach(Step step, uint8_t place, uint64_t now);
			// Someone who left is not waited for, and has to begin again.
			void Forget(uint8_t place);

			// True once everybody needed has reached it, and then not again until they all do so once more, as on the
			// next planet. Never for nobody, and only for the step the match is at. The next step is awaited then.
			bool TakeComplete(Step step, uint8_t neededPlaces, uint64_t now);

			// Whether all have connected, and the match goes on.
			bool HasBegun() const { return mAwaited != Step::Connected; }

			// Whether one of these has reached it, and waits for the others.
			bool HasAnyReached(Step step, uint8_t places) const;

			// Who of those needed has kept the others waiting for too long.
			uint8_t GetLate(Step step, uint8_t neededPlaces, uint64_t now) const;
			// The seconds left for those who are missing, each time they should be warned.
			std::optional<uint32_t> TakeWarning(Step step, uint8_t neededPlaces, uint64_t now);
			uint8_t GetMissing(Step step, uint8_t neededPlaces) const;

		private:
			struct Progress {
				uint8_t places = 0;
				Countdown countdown; // From the first one there
			};

			std::array<Progress, static_cast<size_t>(Step::Count)> mReached {};
			Step mAwaited = Step::Connected;
	};
}

#endif
