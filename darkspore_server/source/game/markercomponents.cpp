// Include
#include "markercomponents.h"

#include "utils/functions.h"

#include <pugixml.hpp>

#include <cmath>

// Game
namespace {
	glm::vec3 ReadVector(const pugi::xml_node& node) {
		return {
			node.child("x").text().as_float(),
			node.child("y").text().as_float(),
			node.child("z").text().as_float()
		};
	}
}

namespace Game {
	TriggerVolumeData TriggerVolumeData::Read(const pugi::xml_node& node) {
		TriggerVolumeData data;
		data.shape = static_cast<TriggerVolumeShape>(node.child("shape").text().as_uint());
		data.activation = static_cast<TriggerActivation>(node.child("triggerActivationType").text().as_uint());
		data.halfSize = 0.5f * glm::vec3(
			node.child("boxWidth").text().as_float(),
			node.child("boxLength").text().as_float(),
			node.child("boxHeight").text().as_float()
		);
		data.offset = ReadVector(node.child("offset"));
		data.radius = node.child(data.shape == TriggerVolumeShape::Capsule ? "capsuleRadius" : "sphereRadius").text().as_float();
		data.secondsToActivate = node.child("timeToActivate").text().as_float();
		data.isOnceOnly = node.child("triggerOnceOnly").text().as_bool();
		data.onEnter = node.child("onEnter").text().as_string();
		data.onEnterScript = node.child("luaCallbackOnEnter").text().as_string();
		data.onEnterEvent = node.child("events").child("onEnterEvent").text().as_string();
		data.onExitEvent = node.child("events").child("onExitEvent").text().as_string();
		return data;
	}

	TriggerArea TriggerVolumeData::AreaAt(const glm::vec3& position, float degrees) const {
		const auto angle = glm::radians(degrees);
		const glm::vec3 forward(-std::sin(angle), std::cos(angle), 0.f);
		const auto center = position + offset;
		return shape == TriggerVolumeShape::Box ? TriggerArea::Box(center, halfSize, forward) : TriggerArea::Sphere(center, radius);
	}

	float TriggerVolumeData::GetClearedRadius() const {
		return shape == TriggerVolumeShape::Box ? 2.f * std::hypot(halfSize.x, halfSize.y) : radius;
	}

	TeleporterData TeleporterData::Read(const pugi::xml_node& node) {
		return {
			.destinationMarkerId = node.child("destinationMarkerId").text().as_uint(),
			.isDeferred = node.child("deferTriggerCreation").text().as_bool(),
			.trigger = TriggerVolumeData::Read(node.child("triggerVolume"))
		};
	}

	SpawnTriggerData SpawnTriggerData::Read(const pugi::xml_node& node, std::string_view markerNoun) {
		const auto kind = markerNoun == "SpawnPoint_DirectorBoss.Noun" ? Kind::Boss
			: markerNoun == "SpawnPoint_HordeTrigger.Noun" ? Kind::Horde : Kind::None;
		return {
			.trigger = TriggerVolumeData::Read(node.child("triggerVolume")),
			.deathEvent = node.child("deathEvent").text().as_string(),
			.challengeOverride = node.child("challengeOverride").text().as_uint(),
			.waveOverride = node.child("waveOverride").text().as_uint(),
			.kind = kind
		};
	}

	std::vector<EventListenerData> EventListenerData::ReadAll(const pugi::xml_node& node) {
		std::vector<EventListenerData> listeners;
		for (const auto& entry : node.child("listener").children("entry")) {
			listeners.push_back({
				.event = entry.child("event").text().as_string(),
				.callback = entry.child("callback").text().as_string(),
				.script = entry.child("luaCallback").text().as_string()
			});
		}
		return listeners;
	}
}
