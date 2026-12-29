
#ifndef _GAME_PARTYSTRENGTH_HEADER
#define _GAME_PARTYSTRENGTH_HEADER

// Include
#include <cstddef>

// Game
// How enemies grow with the number of players. The numbers are EA's, from the tuning file 0x3B01D7F6 in
// ServerData.package (docs/damage.md).
namespace Game::PartyStrength {
	// share is how much of the growth counts, which the host can change.
	// What an enemy's health is multiplied by (0x9e2d20). healthScale is its own playerCountHealthScale: 0 for what
	// breaks as easily for four as for one.
	float Health(size_t players, float healthScale, float share = 1.f);

	// What anything but a hero deals and heals is multiplied by, unless the attack says IgnorePlayerCount.
	float Damage(size_t players, float share = 1.f);
}

#endif
