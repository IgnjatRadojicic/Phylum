
#ifndef _GAME_PARTYSTEPS_HEADER
#define _GAME_PARTYSTEPS_HEADER

// Include
#include <array>
#include <cstddef>
#include <cstdint>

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

			// Milliseconds the first one there waits for the others. Our own rule.
			static constexpr uint64_t longestWait = 120'000;

			void Reach(Step step, uint8_t place, uint64_t now);
			// Someone who left is not waited for, and has to begin again.
			void Forget(uint8_t place);

			// True once everybody needed has reached it, and then not again until they all do so once more, as on the
			// next planet. Never for nobody.
			bool TakeComplete(Step step, uint8_t neededPlaces);

			// Who of those needed has kept the others waiting for too long.
			uint8_t GetLate(Step step, uint8_t neededPlaces, uint64_t now) const;

		private:
			struct Progress {
				uint8_t places = 0;
				uint64_t since = 0; // When the first one came
			};

			std::array<Progress, static_cast<size_t>(Step::Count)> mReached {};
	};
}

#endif
