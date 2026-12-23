
// Include
#include "teleporterroute.h"

#include <glm/trigonometric.hpp>

// Game
namespace Game {
	std::optional<TeleporterRoute> TeleporterRoute::Through(std::string_view onEnter, const TeleporterEnd& from, const TeleporterEnd& to) {
		if (onEnter == "HordeGateTeleporter_OnEnter") { // 0xa1cb20
			return TeleporterRoute { "HordeGateTeleporter", { to.position.x, to.position.y, to.position.z } };
		}
		if (onEnter == "Teleporter_OnEnter") { // 0xa1c740
			return TeleporterRoute { "TeleporterModifier", { to.position.x, to.position.y, to.position.z } };
		}
		if (onEnter == "TunnelTeleporter_OnEnter") { // 0xa1c820: the hero walks in at one end and out at the other
			return TeleporterRoute { "TunnelTeleporterModifier", {
				to.position.x, to.position.y, to.position.z,
				from.position.x, from.position.y, from.position.z,
				glm::radians(from.degrees), glm::radians(to.degrees)
			} };
		}
		return std::nullopt;
	}
}
