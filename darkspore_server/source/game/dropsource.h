
#ifndef _GAME_DROPSOURCE_HEADER
#define _GAME_DROPSOURCE_HEADER

// Include
#include "markercomponents.h"
#include "noun.h"

#include <cstdint>

// Game
namespace Game {
	class Instance;
	class Object;

	// DropSource
	// What the drop rules ask about the things in the world.
	class DropSource {
		public:
			// An interactable's own challenge value, or an enemy's.
			static int32_t WorthOf(const Instance& game, const Object& source);
			static NpcType TypeOf(const Instance& game, const Object& source);

			// Where a hero touches a thing lying on the ground.
			static TriggerVolumeData TouchArea(const Object& dropped);
	};
}

#endif
