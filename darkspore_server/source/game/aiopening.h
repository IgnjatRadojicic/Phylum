#ifndef _GAME_AIOPENING_HEADER
#define _GAME_AIOPENING_HEADER

// Include
#include <cstdint>
#include <string>

// Game
namespace Game {
	// AIOpening
	// How an NPC gets into a fight. It has one of two starts: usually hidden, and it then beams or
	// drops in on whoever it notices, or in plain sight, wandering, and it then only turns to them.
	// It notices once; after that it idles and fights as its AI definition says. Once it has lost
	// everyone, the next one it notices gets the subsequent-aggro ability (robots switch on again).
	// The client keeps the start at +0x588 of its agent data and "has noticed" at +0x555. Which
	// ability answers what was decided on EA's server: read from the data's names here.
	class AIOpening {
		public:
			struct Start {
				std::string idle;
				uint32_t ability = 0;
				// When an ally raised the alarm; 0 when it opens the same either way.
				uint32_t alertedAbility = 0;
			};

			// roll is a random number from 0 to 1; below secondaryChance the NPC takes the second start.
			AIOpening(Start first, Start second, uint32_t subsequentAbility, float secondaryChance, float roll);

			bool IsFighting() const;

			// What it idles with until it notices someone. Empty when its passive idle serves.
			const std::string& Idle() const;

			// It notices someone: the ability it opens with, 0 for none.
			uint32_t Notice(bool alerted);

			// Nobody is left to fight.
			void LoseEveryone();

			// The scripts' OverrideFirstAggro and IgnoreFirstAggro: another opening, or none.
			void Override(uint32_t ability);
			void Skip();

		private:
			enum class State : uint8_t {
				Unaware,
				Fighting,
				Lost
			};

			Start mStart;
			uint32_t mSubsequentAbility = 0;
			State mState = State::Unaware;
	};
}

#endif
