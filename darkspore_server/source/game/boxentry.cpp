
// Include
#include "boxentry.h"

#include <algorithm>

// Game
namespace Game {
	std::optional<float> FindBoxEntry(const glm::vec3& from, const glm::vec3& path, const glm::vec3& minimum, const glm::vec3& maximum) {
		float entry = 0;
		float exit = 1;
		for (int axis = 0; axis < 3; ++axis) {
			if (path[axis] == 0) {
				if (from[axis] < minimum[axis] || from[axis] > maximum[axis]) {
					return std::nullopt;
				}
				continue;
			}

			const float first = (minimum[axis] - from[axis]) / path[axis];
			const float second = (maximum[axis] - from[axis]) / path[axis];
			entry = std::max(entry, std::min(first, second));
			exit = std::min(exit, std::max(first, second));
			if (entry > exit) {
				return std::nullopt;
			}
		}
		return entry;
	}
}
