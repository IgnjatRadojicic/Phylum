
#ifndef _GAME_SHIPLESSONS_HEADER
#define _GAME_SHIPLESSONS_HEADER

// Include
#include <cstdint>

// Game
namespace Game {
	// ShipLessons
	// The first lessons on the ship: activate a third hero, add it to the squad, go to the editor. The client keeps the
	// steps between the first and the last to itself (0x5187E0), and then one who left there would be asked for a hero they
	// can no longer activate, with every way out of the room locked. So the step comes from what they have.
	class ShipLessons {
		public:
			static constexpr uint32_t activateHero = 3000, addToSquad = 4000, goToEditor = 5000, inEditor = 6000;

			static uint32_t StepAtLogin(uint32_t step, bool canActivate, bool isSquadFull) {
				if (step < activateHero || step >= inEditor) {
					return step;
				}
				if (canActivate) {
					return activateHero;
				}
				return isSquadFull ? goToEditor : addToSquad;
			}
	};
}

#endif
