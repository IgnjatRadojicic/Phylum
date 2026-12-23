
#ifndef _GAME_ITEMVALUES_HEADER
#define _GAME_ITEMVALUES_HEADER

// Include
#include "itemstats.h"

#include <pugixml.hpp>

// Game
namespace Game {
	// What a prefix or suffix file (without its percent signs) says it raises.
	AttributeValues ReadItemValues(const pugi::xml_node& node);
}

#endif
