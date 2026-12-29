
#ifndef _GAME_DAMAGESTEAL_HEADER
#define _GAME_DAMAGESTEAL_HEADER

// Include
#include "attributes.h"

// Predefined
namespace Game {
	class Instance;
	class Object;
}

// Game
namespace Game {
	// DamageSteal
	// Gives the attacker the share of its damage that LifeSteal and ManaSteal turn into health and power, an area
	// attack's only half (MagicNumbers).
	class DamageSteal {
		public:
			explicit DamageSteal(Instance& game);

			// With the attributes the attack was made with, or the attacker's own when there are none.
			void Apply(Object& attacker, const AttributesPtr& snapshot, float damage, Descriptors descriptors);

		private:
			Instance& mGame;
	};
}

#endif
