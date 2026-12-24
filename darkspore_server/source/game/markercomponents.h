#ifndef _GAME_MARKERCOMPONENTS_HEADER
#define _GAME_MARKERCOMPONENTS_HEADER

// Include
#include "triggerarea.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace pugi {
	class xml_node;
}

// Game
// What a level's marker can carry besides a place and a noun (SharedComponentData).
namespace Game {
	enum class TriggerVolumeShape : uint32_t {
		Sphere = 0,
		Box,
		Capsule
	};

	// Whose coming sets a trigger off (Darkspore.exe 0xa16130).
	enum class TriggerActivation : uint32_t {
		EachObject = 0,
		EachHero,
		FirstHero, // The first player's hero in, and out again once the last has left
		AllHeroes  // Once every player's hero is in
	};

	// A place that does something when someone comes in.
	struct TriggerVolumeData {
		TriggerVolumeShape shape = TriggerVolumeShape::Sphere;
		TriggerActivation activation = TriggerActivation::EachObject;

		// From the middle: across, along and up. The files give full sizes.
		glm::vec3 halfSize {};
		glm::vec3 offset {};
		float radius = 0.f;

		// How long someone has to stay first.
		float secondsToActivate = 0.f;
		bool isOnceOnly = false;

		// The engine function to run, and the event to announce.
		std::string onEnter;
		std::string onEnterEvent;
		std::string onEnterScript; // Runs instead, and may do it later
		std::string onExitEvent;

		// Its area for a marker there, turned by degrees about the up axis.
		TriggerArea AreaAt(const glm::vec3& position, float degrees) const;

		// How far around its marker no other enemies are to come, for a horde or a boss (0x9fae10). A box counts
		// with its full width and length, so this reaches further than the area.
		float GetClearedRadius() const;

		static TriggerVolumeData Read(const pugi::xml_node& node);
	};

	struct TeleporterData {
		uint32_t destinationMarkerId = 0;
		bool isDeferred = false; // Shut until an event opens it, as the horde gates are
		TriggerVolumeData trigger;

		static TeleporterData Read(const pugi::xml_node& node);
	};

	// A trigger that brings enemies: a horde or a boss.
	struct SpawnTriggerData {
		TriggerVolumeData trigger;
		std::string deathEvent; // Announced once they are all dead
		uint32_t challengeOverride = 0; // 0 for the director's own
		uint32_t waveOverride = 0;

		// The kind of marker says which it is. Some name no function, and the event is called differently
		// from level to level.
		enum class Kind { None, Horde, Boss };
		Kind kind = Kind::None;

		bool IsHorde() const { return kind == Kind::Horde; }
		bool IsBoss() const { return kind == Kind::Boss; }

		static SpawnTriggerData Read(const pugi::xml_node& node, std::string_view markerNoun);
	};

	// What an object does when an event is announced, such as a door that closes for a horde.
	struct EventListenerData {
		std::string event;
		std::string callback; // A function of the engine
		std::string script;   // Or one of a script, such as nLevelObject.OnTreeDeath

		static std::vector<EventListenerData> ReadAll(const pugi::xml_node& node);
	};
}

#endif
