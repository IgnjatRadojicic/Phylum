
#ifndef _GAME_EARNINGS_HEADER
#define _GAME_EARNINGS_HEADER

// Include
#include <array>
#include <cstdint>

// Game
namespace Game {
	// Earnings
	// What a player found on a planet, or on all of them since the ship.
	struct Earnings {
		uint32_t dna = 0;
		uint32_t experience = 0;

		Earnings& operator+=(const Earnings& other) {
			dna += other.dna;
			experience += other.experience;
			return *this;
		}
	};

	using PlayerEarnings = std::array<Earnings, 4>;
}

#endif
