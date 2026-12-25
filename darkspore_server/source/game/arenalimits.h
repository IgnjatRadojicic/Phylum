
#ifndef _GAME_ARENALIMITS_HEADER
#define _GAME_ARENALIMITS_HEADER

// Game
namespace Game {
	// ArenaLimits
	// How strong class and gear make a hero in a PvP match. Boosts come after it and may go further
	// (Darkspore.exe 0x9e2800: limit of the class, 0x9bfce0, 0x9e2330, then 0x9e2680).
	class ArenaLimits {
		public:
			// The ship's last upgrades raise the limits of a class up to 250 times. In a match they count no further than this.
			static constexpr float mostOfClass = 5.f; // LabsTuning 0x0F3AF2AB
			// On top of a hero's greatest health. What a hero summons takes its share of it.
			static constexpr float extraHealth = 1'000.f; // LabsTuning 0xAFA405AA

			static float LimitScale(float bought);
	};
}

#endif
