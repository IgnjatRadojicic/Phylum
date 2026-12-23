#ifndef _GAME_AIOPENING_HEADER
#define _GAME_AIOPENING_HEADER

// Include
#include <cstdint>
#include <string>

// Game
namespace Game {
	// AIOpening
	// What an NPC does before its first fight. It has one of two starts: usually hidden, and it then
	// beams or drops in on whoever it notices, or in plain sight, wandering, and it then only turns to
	// them. It notices once; after that it idles and fights as its AI definition says.
	// The client keeps the start at +0x588 of its agent data and "has noticed" at +0x555.
	class AIOpening {
		public:
			struct Start {
				std::string idle;
				uint32_t ability = 0;
			};

			// roll is a random number from 0 to 1; below secondaryChance the NPC takes the second start.
			AIOpening(Start first, Start second, float secondaryChance, float roll);

			bool HasNoticed() const;

			// What it idles with until it notices someone. Empty when its passive idle serves.
			const std::string& Idle() const;

			// It notices someone: the ability it opens with, 0 for none.
			uint32_t Notice();

		private:
			Start mStart;
			bool mNoticed = false;
	};
}

#endif
