
#ifndef _GAME_TELEPORTERROUTE_HEADER
#define _GAME_TELEPORTERROUTE_HEADER

// Include
#include <glm/vec3.hpp>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

// Game
namespace Game {
	// Where a marker stands, turned by degrees about the up axis.
	struct TeleporterEnd {
		glm::vec3 position {};
		float degrees = 0.f;
	};

	// TeleporterRoute
	// How a level's teleporter takes a hero along: one of the game's own modifiers does the moving, and
	// is told by numbers where to (docs/director.md).
	struct TeleporterRoute {
		std::string modifier;
		std::vector<float> properties;

		// By the function its trigger names; none for any other.
		static std::optional<TeleporterRoute> Through(std::string_view onEnter, const TeleporterEnd& from, const TeleporterEnd& to);
	};
}

#endif
