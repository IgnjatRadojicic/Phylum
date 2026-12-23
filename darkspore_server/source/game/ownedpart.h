
#ifndef _GAME_OWNEDPART_HEADER
#define _GAME_OWNEDPART_HEADER

// Include
#include "itemroller.h"

#include "sporenet/part.h"

// Game
namespace Game {
	// A rolled item as a player owns it, made now.
	SporeNet::Part MakeOwnedPart(const RolledItem& item);
}

#endif
