
#ifndef _GAME_HEROPAGE_HEADER
#define _GAME_HEROPAGE_HEADER

// Include
#include "sporenet/part.h"
#include "sporenet/profilepage.h"

#include <cstdint>
#include <string>

// Game
namespace Game {
	// What the page of one hero shows: its abilities and the items its player put on it. Nothing is worn by a hero that is
	// not the player's yet; its number is the noun's then.
	SporeNet::HeroDetails DescribeHeroPage(const SporeNet::ProfileHero& hero, uint32_t noun, std::string descriptionKey, int64_t owner,
		const SporeNet::Parts& parts);
}

#endif
