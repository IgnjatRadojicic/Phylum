
#ifndef _SPORENET_SHIPUPGRADES_HEADER
#define _SPORENET_SHIPUPGRADES_HEADER

// Include
#include "account.h"

// SporeNet
namespace SporeNet {
	// ShipUpgrades
	// What the ship sells for DNA besides weapons: the game's UnlocksTuning (docs/items.md).
	class ShipUpgrades {
		public:
			// Pays for an upgrade and gives it, if the account may have it: the level, the upgrade before it and the DNA.
			static bool Buy(Account& account, uint32_t id);
	};
}

#endif
