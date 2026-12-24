#ifndef _GAME_APPROACHSIDE_HEADER
#define _GAME_APPROACHSIDE_HEADER

// Include
#include <cstdint>

// Game
namespace Game {
	// Which side of its target an agent walks up to, as an angle in radians from where it comes from.
	// Each agent first takes its own, turned by its id, or two coming from one way stood inside each
	// other. The further off it stops, the smaller that turn: a shooter that stops 13 off walked into a
	// corner of the room to shoot from its side. Where that one cannot be reached (a wall, a machine), the next tries go straight at the
	// target and then around it. After the last it starts over.
	float ApproachSide(uint32_t agent, uint32_t attempt, float stopDistance);
}

#endif
