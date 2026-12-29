
// Include
#include "partystrength.h"

#include <array>

// Game
namespace Game::PartyStrength {
	namespace {
		// For 1, 2, 3 and 4 players.
		constexpr std::array healthShares { 0.f, 1.f, 2.f, 3.f };	// 0xE9EB96D1
		constexpr std::array damage { 1.f, 1.4f, 1.8f, 2.2f };		// 0xDD13D570
	}

	float Health(size_t players, float healthScale, float share) {
		// Any other number counts as one player, as in the game (0x9ce960, 0x9ce9b0).
		const float more = players >= 1 && players <= healthShares.size() ? healthShares[players - 1] : 0.f;
		return 1.f + more * healthScale * share;
	}

	float Damage(size_t players, float share) {
		return players >= 1 && players <= damage.size() ? 1.f + (damage[players - 1] - 1.f) * share : 1.f;
	}
}
