#ifndef _GAME_HEALING_HEADER
#define _GAME_HEALING_HEADER

// Game
namespace Game {
	// Healing
	// How much more than its written amount a heal gives, before criticals and the target's own reduction
	// (client 0x9e5d10). A script can ask for the written amount instead.
	struct Healing {
		float coefficient = 0.f;     // Of the heal, for each point of the healer's main attribute above the ignored ones
		float mainAttribute = 0.f;
		float ignoredPoints = 0.f;
		float increase = 0.f;        // HealIncrease, and HoTDoneIncrease for a heal over time
		float levelMultiplier = 1.f; // As for damage: the level and the number of players
		bool isByHero = false;

		// A hero's grows with the main attribute, anything else's and that of nobody with the level.
		float Scale() const;
	};
}

#endif
