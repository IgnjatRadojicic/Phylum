
#ifndef _RAKNET_WIREQUATERNION_HEADER
#define _RAKNET_WIREQUATERNION_HEADER

// Include
#include <glm/gtc/quaternion.hpp>

// RakNet
namespace RakNet {
	// WireQuaternion
	// An orientation as the client sends it: x, y, z, w. glm::quat keeps w first in memory, so a packet
	// copied over one turned every value one place and put a hero's shots beside or below its hands.
	struct WireQuaternion {
		float x;
		float y;
		float z;
		float w;

		operator glm::quat() const { return glm::quat(w, x, y, z); }
	};

	static_assert(sizeof(WireQuaternion) == 16);
}

#endif
