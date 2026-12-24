
#ifndef _GAME_ATTRIBUTELIMITS_HEADER
#define _GAME_ATTRIBUTELIMITS_HEADER

// Include
#include "attributes.h"

// Game
namespace Game {
	// AttributeLimits
	// How far an attribute can go. The numbers are the game's own, from its tuning file 0x3b01d7f6
	// (ServerData.package); the client applies them each time it works an attribute out (0x9e2e70).
	class AttributeLimits {
		public:
			// The final value, after every change (property 0xd5ef1d1f). An ordinary enemy grows without limit;
			// heroes and what they summon do not.
			static float Final(AttributeType type, float value, bool isOrdinaryEnemy);

			// What class and gear alone may give a hero (property 0x93b7e2b5).
			static float Worn(AttributeType type, float value);
	};
}

#endif
