// Include
#include <doctest/doctest.h>

#include "game/objectives.h"

using Game::ObjectiveEvent;
using Game::ObjectiveEventType;
using Game::ObjectiveMedal;
using Game::Objectives;
using Game::ObjectiveScript;
using Game::ObjectiveUpdate;

namespace {
	// Counts deaths: gold at two.
	ObjectiveScript CountDeaths(Objectives*& objectives, int& deaths) {
		return {
			.id = 7,
			.handledEvents = static_cast<uint32_t>(ObjectiveEventType::Death),
			.isGroup = true,
			.voiceover = 99,
			.start = [&objectives] { objectives->SetNumber(7, Objectives::allPlayers, 1, 2, false, false); },
			.handle = [&objectives, &deaths](const ObjectiveEvent&) {
				++deaths;
				objectives->SetNumber(7, Objectives::allPlayers, 0, static_cast<uint32_t>(deaths), true, true);
			},
			.status = [&deaths](uint8_t) { return deaths >= 2 ? ObjectiveMedal::Gold : ObjectiveMedal::Failed; }
		};
	}
}

TEST_CASE("an objective hears only the events it asks for, and its numbers go out") {
	std::vector<ObjectiveUpdate> updates;
	Objectives objectives([&updates](const ObjectiveUpdate& update) { updates.push_back(update); });
	Objectives* self = &objectives;
	int deaths = 0;
	objectives.Start({ CountDeaths(self, deaths) }, 1);
	CHECK(updates.empty());

	objectives.Send({ ObjectiveEventType::Damage });
	CHECK(deaths == 0);

	objectives.Send({ ObjectiveEventType::Death });
	REQUIRE(updates.size() == 1);
	CHECK(updates[0].numbers == Game::ObjectiveRecord::Numbers { 1, 2, 0 });
	CHECK(updates[0].medal == ObjectiveMedal::InProgress);
	CHECK(updates[0].voiceover == 0);

	objectives.Send({ ObjectiveEventType::Death });
	CHECK(updates[1].medal == ObjectiveMedal::Gold);
	CHECK(updates[1].voiceover == 99);
	CHECK(updates[1].isShown);
}

TEST_CASE("a medal is only missed once the level is over, and only by those who play") {
	Objectives objectives([](const ObjectiveUpdate&) {});
	Objectives* self = &objectives;
	int deaths = 0;
	objectives.Start({ CountDeaths(self, deaths) }, 1);
	CHECK(objectives.GetRecords(false)[0].medals[0] == ObjectiveMedal::InProgress);
	CHECK(objectives.GetRecords(true)[0].medals[0] == ObjectiveMedal::Failed);
	CHECK(objectives.CountMedals()[0].gold == 0);

	deaths = 2;
	CHECK(objectives.CountMedals()[0].gold == 1);
	CHECK(objectives.CountMedals()[1].gold == 0);
}

TEST_CASE("a level has as many objectives as the screen fits, with the crystals among them") {
	const auto first = [](size_t) -> size_t { return 0; };
	CHECK(Objectives::Choose({ "a", "b" }, first) == std::vector<std::string> { "a", "b" });

	size_t next = 0;
	const auto chosen = Objectives::Choose({ "LootCrystals", "a", "b", "c", "d", "e" }, [&next](size_t) { return next++; });
	CHECK(chosen == std::vector<std::string> { "LootCrystals", "b", "c", "d", "e" });
}
