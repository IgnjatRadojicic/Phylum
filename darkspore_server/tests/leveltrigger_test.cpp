// Include
#include <doctest/doctest.h>

#include "game/leveltrigger.h"

#include <pugixml.hpp>

using namespace Game;
using Visitors = std::vector<LevelTrigger::Visitor>;
using Heroes = std::vector<uint32_t>;

namespace {
	TriggerVolumeData Sphere(TriggerActivation activation) {
		TriggerVolumeData data;
		data.activation = activation;
		data.radius = 10.f;
		return data;
	}

	// The hero of a player, at a distance from the middle.
	LevelTrigger::Visitor At(uint32_t player, uint32_t hero, float distance) {
		return { player, hero, { distance, 0, 0 }, 1.f };
	}
}

TEST_CASE("a trigger volume is read with its full box sizes halved") {
	pugi::xml_document document;
	REQUIRE(document.load_string(R"(
		<triggerVolume>
			<onEnter>HordeTrigger_OnEnterPlayer</onEnter>
			<events><onEnterEvent>horde triggered</onEnterEvent></events>
			<shape>1</shape>
			<timeToActivate>2.0</timeToActivate>
			<triggerOnceOnly>true</triggerOnceOnly>
			<triggerActivationType>3</triggerActivationType>
			<boxWidth>60.0</boxWidth><boxLength>40.0</boxLength><boxHeight>20.0</boxHeight>
		</triggerVolume>)"));
	const auto data = TriggerVolumeData::Read(document.child("triggerVolume"));
	CHECK(data.shape == TriggerVolumeShape::Box);
	CHECK(data.activation == TriggerActivation::AllHeroes);
	CHECK(data.halfSize == glm::vec3(30, 20, 10));
	CHECK(data.secondsToActivate == 2.f);
	CHECK(data.isOnceOnly);
	CHECK(data.onEnter == "HordeTrigger_OnEnterPlayer");
	CHECK(data.onEnterEvent == "horde triggered");
}

TEST_CASE("each hero counts on the way in and out") {
	LevelTrigger trigger(Sphere(TriggerActivation::EachHero), {}, 0.f);
	CHECK(trigger.Update({ At(1, 10, 20), At(2, 20, 5) }, 0).entered == Heroes { 20 });
	CHECK(trigger.Update({ At(1, 10, 5), At(2, 20, 5) }, 50).entered == Heroes { 10 });
	CHECK(trigger.Update({ At(1, 10, 5), At(2, 20, 50) }, 100).exited == Heroes { 20 });
}

TEST_CASE("swapping heroes inside is not coming in") {
	LevelTrigger trigger(Sphere(TriggerActivation::EachHero), {}, 0.f);
	CHECK(trigger.Update({ At(1, 10, 0) }, 0).entered == Heroes { 10 });
	CHECK(trigger.Update({ At(1, 11, 0) }, 50).entered.empty());
	CHECK(trigger.Update({ At(1, 11, 50) }, 100).exited == Heroes { 11 });
}

TEST_CASE("the first hero in and the last one out") {
	LevelTrigger trigger(Sphere(TriggerActivation::FirstHero), {}, 0.f);
	CHECK(trigger.Update({ At(1, 10, 0), At(2, 20, 50) }, 0).entered == Heroes { 10 });
	CHECK(trigger.Update({ At(1, 10, 0), At(2, 20, 0) }, 50).entered.empty());
	CHECK(trigger.Update({ At(1, 10, 50), At(2, 20, 0) }, 100).exited.empty());
	CHECK(trigger.Update({ At(1, 10, 50), At(2, 20, 50) }, 150).exited.size() == 1);
}

TEST_CASE("a trigger can wait for everyone") {
	LevelTrigger trigger(Sphere(TriggerActivation::AllHeroes), {}, 0.f);
	CHECK(trigger.Update({ At(1, 10, 0), At(2, 20, 50) }, 0).entered.empty());
	CHECK(trigger.Update({ At(1, 10, 0), At(2, 20, 0) }, 50).entered.size() == 1);
	CHECK(trigger.Update({}, 100).entered.empty());
}

TEST_CASE("a hero has to stay for the time a trigger asks") {
	auto data = Sphere(TriggerActivation::EachHero);
	data.secondsToActivate = 2.f;
	LevelTrigger trigger(data, {}, 0.f);
	CHECK(trigger.Update({ At(1, 10, 0) }, 1000).entered.empty());
	CHECK(trigger.Update({ At(1, 10, 50) }, 2000).exited.empty());
	CHECK(trigger.Update({ At(1, 10, 0) }, 3000).entered.empty());
	CHECK(trigger.Update({ At(1, 10, 0) }, 4999).entered.empty());
	CHECK(trigger.Update({ At(1, 10, 0) }, 5000).entered == Heroes { 10 });
}

TEST_CASE("a trigger for once does not go off again") {
	auto data = Sphere(TriggerActivation::EachHero);
	data.isOnceOnly = true;
	LevelTrigger trigger(data, {}, 0.f);
	CHECK(trigger.Update({ At(1, 10, 0) }, 0).entered.size() == 1);
	CHECK(trigger.Update({ At(1, 10, 50) }, 50).exited.empty());
	CHECK(trigger.Update({ At(1, 10, 0) }, 100).entered.empty());
}

TEST_CASE("a box turns with its marker") {
	auto data = Sphere(TriggerActivation::EachHero);
	data.shape = TriggerVolumeShape::Box;
	data.halfSize = { 30, 2, 5 };
	// Turned a quarter, its width goes along Y.
	LevelTrigger trigger(data, {}, 90.f);
	CHECK(trigger.Update({ At(1, 10, 20) }, 0).entered.empty());
	CHECK(trigger.Update({ { 1, 10, { 0, 20, 0 }, 1.f } }, 50).entered.size() == 1);
}
