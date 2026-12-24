// Include
#include <doctest/doctest.h>

#include "game/markercomponents.h"

#include <pugixml.hpp>

using Game::SpawnTriggerData;

TEST_CASE("A spawn trigger is a boss's or a horde's by its marker, whatever it names") {
	pugi::xml_document document;
	REQUIRE(document.load_string("<spawnTrigger><triggerVolume><events><onEnterEvent>lvl 4 boss arena</onEnterEvent></events></triggerVolume>"
		"<deathEvent>done</deathEvent></spawnTrigger>"));
	const auto node = document.child("spawnTrigger");

	const auto boss = SpawnTriggerData::Read(node, "SpawnPoint_DirectorBoss.Noun");
	CHECK(boss.IsBoss());
	CHECK_FALSE(boss.IsHorde());
	CHECK(boss.trigger.onEnterEvent == "lvl 4 boss arena");
	CHECK(boss.deathEvent == "done");

	CHECK(SpawnTriggerData::Read(node, "SpawnPoint_HordeTrigger.Noun").IsHorde());
	CHECK_FALSE(SpawnTriggerData::Read(node, "Something.Noun").IsBoss());
}

TEST_CASE("A horde keeps other enemies away by its full width and length") {
	Game::TriggerVolumeData trigger;
	trigger.radius = 7.f;
	CHECK(trigger.GetClearedRadius() == 7.f);
	trigger.shape = Game::TriggerVolumeShape::Box;
	trigger.halfSize = { 15.f, 20.f, 100.f };
	CHECK(trigger.GetClearedRadius() == doctest::Approx(50.f));
}
