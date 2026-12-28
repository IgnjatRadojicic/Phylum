// Include
#include <doctest/doctest.h>

#include "game/campaign.h"
#include "game/chainrun.h"

using namespace Game;

TEST_CASE("The campaign knows its levels and the films between them") {
	const Campaign campaign({ { .name = "one", .film = 1 }, { .name = "two", .film = 2, .filmBetween = 3 }, { .name = "three", .filmAfter = 4 } });
	REQUIRE(campaign.GetLast() == 3);
	CHECK(campaign.Get(1)->name == "one");
	CHECK(campaign.Get(3)->name == "three");
	CHECK(campaign.Get(0) != nullptr);
	CHECK(campaign.Get(4) == nullptr);

	CHECK(campaign.FilmAfter(1) == 3);
	CHECK(campaign.FilmAfter(2) == 0);
	CHECK(campaign.FilmAfter(3) == 4);
}

TEST_CASE("A run adds up its planets") {
	ChainRun run;
	ChainRun::Medals medals {};
	medals[0] = { .bronze = 1, .silver = 0, .gold = 2 };
	ChainRun::Players deeds {};
	deeds[0].playerIndex = 0;
	deeds[0].kills = 7;
	deeds[0].damageDealt = 1.5f;
	const Game::PlayerEarnings earnings { { { .dna = 5, .experience = 60 } } };
	run.Add(medals, deeds, earnings);
	run.Add(medals, deeds, earnings);

	CHECK(run.GetPlanets() == 2);
	CHECK(run.GetMedals()[0].gold == 4);
	CHECK(run.GetDeeds()[0].kills == 14);
	CHECK(run.GetEarnings()[0].dna == 10);
	CHECK(run.GetEarnings()[0].experience == 120);
	CHECK(run.GetDeeds()[0].damageDealt == 3.f);
	CHECK(run.GetDeeds()[0].playerIndex == 0);
	CHECK(run.GetDeeds()[1].playerIndex == 0xFF);
}

TEST_CASE("Fuel tanks say how many planets fit into a run") {
	CHECK(ChainRun::MostPlanets(0) == 2);
	CHECK(ChainRun::MostPlanets(3) == 3);
	CHECK(ChainRun::MostPlanets(9) == 5);
}

TEST_CASE("a ship with the last upgrade flies on without end, any other goes home at its limit") {
	ChainRun run;
	for (int planet = 0; planet < 4; ++planet) {
		run.Add({}, {}, {});
	}
	CHECK_FALSE(run.CanFlyOn(ChainRun::MostPlanets(4)));
	CHECK(run.CanFlyOn(ChainRun::MostPlanets(5)));
	for (int planet = 0; planet < 20; ++planet) {
		run.Add({}, {}, {});
	}
	CHECK(run.CanFlyOn(ChainRun::MostPlanets(5)));
}
