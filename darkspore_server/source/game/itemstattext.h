
#ifndef _GAME_ITEMSTATTEXT_HEADER
#define _GAME_ITEMSTATTEXT_HEADER

// Include
#include "itemstats.h"

#include <string>

// Game
namespace Game {
	// What an item raises, as the game's web pages read it: "STR,12,0;CRTD,5,0;". They have a text for each of these keys.
	std::string ItemStatText(const AttributeValues& values);
}

#endif
