
#ifndef _GAME_VICTIMDAMAGE_HEADER
#define _GAME_VICTIMDAMAGE_HEADER

// Include
#include "attributes.h"

#include <optional>

// Game
namespace Game {
	// VictimTraits
	// What the one who is hit brings against a hit: shares, except for the flat points.
	struct VictimTraits {
		float increase = 0; // PhysicalDamageIncrease or EnergyDamageIncrease, which "vulnerability" debuffs give
		float flat = 0; // The same, in points for each hit
		float typeResistance = 0; // Against the damage's genesis type
		bool isOfEnemysType = false; // A hero hit by an enemy of its own genesis type
	};

	// VictimDamage
	// The victim's side of a hit, as AttackerDamage is the attacker's. See docs/damage.md.
	class VictimDamage {
		public:
			// The type's resistance, or nothing for generic damage.
			static std::optional<AttributeType> ResistanceTo(DamageType type);
			// Whether two creatures share one of the five genesis types; the bosses that change theirs have none.
			static bool IsSameType(uint32_t creatureType, uint32_t other);
			static float Apply(float damage, const VictimTraits& traits);
	};
}

#endif
