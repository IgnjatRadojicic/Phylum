
#ifndef _GAME_ARENALIMITS_HEADER
#define _GAME_ARENALIMITS_HEADER

// Game
namespace Game {
	// ArenaLimits
	// How strong a creature can be in a PvP match, after its class, its gear and everything that works on it
	// (Darkspore.exe 0x9e2800, 0x9e2330, 0x9bfce0). A limit of the class is 0 where it has none.
	class ArenaLimits {
		public:
			// Below the ship's last upgrades, which go up to 250 (HeroGear::LimitScale): in a match they count no further.
			static constexpr float mostOfClass = 5.f; // LabsTuning 0x0F3AF2AB
			// On top of the greatest health of a player's heroes.
			static constexpr float extraHealth = 1'000.f; // LabsTuning 0xAFA405AA

			// Any value but health.
			static float Within(float value, float classLimit);

			// A creature that no player leads, such as a summoned one, gets nothing on top. It has no limit of a class either, so
			// the extra health is all it can have.
			static float MaxHealth(float health, float classLimit, bool isHero);
	};
}

#endif
