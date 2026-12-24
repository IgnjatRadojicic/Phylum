
#ifndef _GAME_APPROACHSIDE_HEADER
#define _GAME_APPROACHSIDE_HEADER

// Include
#include <cstdint>

// Game
namespace Game {
	// Where an agent walks to attack: the angle in radians from where it comes from, and how far from its target.
	struct Approach {
		float angle = 0;
		float distance = 0;
	};

	// One that bites goes to a side of its own, turned by its id, or two coming from one way stood inside each
	// other. Where that one cannot be reached (a wall, a machine), the next tries go straight at the target and
	// then around it. After the last it starts over.
	// One that shoots goes straight at its target until it is in reach, as the client's follow does (0xa149c0). If
	// it is in reach and something is in the way, or it stands at the edge of its range and still cannot shoot, it goes
	// nearer with each try, and then around it. Never further off: sent to the edge of its range from there, the
	// tutorial's Quadra walked away from a hero that came at it.
	Approach ChooseApproach(uint32_t agent, uint32_t attempt, float stopDistance, float distanceNow);
}

#endif
