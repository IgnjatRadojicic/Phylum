#ifndef _GAME_SQUADSHARING_HEADER
#define _GAME_SQUADSHARING_HEADER

// Include
#include <span>

// Game
namespace Game {
	// SquadSharing
	// How a hero under Soul Link (DistributeDamageAmongSquad) shares with the living heroes in reserve.
	namespace SquadSharing {
		struct Reserve {
			float health = 0;
			float maxHealth = 0;
		};

		// Healing the hero had no room for, in equal parts; what one has no room for goes to the others (0x9e5190).
		void Heal(std::span<Reserve> reserves, float amount);

		// Damage in equal parts, the hero's own included, which is returned. The client has no code for
		// this: it follows the ability's description. A reserve is never killed this way.
		float Hurt(std::span<Reserve> reserves, float amount);
	}
}

#endif
