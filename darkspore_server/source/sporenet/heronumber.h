
#ifndef _SPORENET_HERO_NUMBER_HEADER
#define _SPORENET_HERO_NUMBER_HEADER

// Include
#include <cstdint>

// SporeNet
namespace SporeNet {
	// HeroNumber
	// The client keeps on disk which body belongs to which hero's number, for all players of that computer together
	// (0x661230), and a hero just activated does not replace an entry that is there (0x661a30). Counted from one in each
	// account, a new Wraith was number 4 like another player's Blitz, and turned into him in the hero room. So a number is
	// drawn that nobody else has, as every hero of the original's servers had one of its own.
	class HeroNumber {
		public:
			static constexpr uint32_t lowest = 1'000'000; // Above those of older saves, which counted
			static constexpr uint32_t highest = 0x7FFFFFFF;

			// roll(lowest, highest) gives a random number, isTaken(number) says whether a hero of the account has it.
			template<typename Roll, typename IsTaken>
			static uint32_t Draw(Roll&& roll, IsTaken&& isTaken) {
				uint32_t number;
				do {
					number = roll(lowest, highest);
				} while (isTaken(number));
				return number;
			}
	};
}

#endif
