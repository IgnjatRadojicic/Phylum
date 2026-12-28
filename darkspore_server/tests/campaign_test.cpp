// Include
#include <doctest/doctest.h>

#include "game/campaign.h"
#include "game/chainrun.h"
#include "utils/functions.h"

#include <ostream>
#include <thread>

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

TEST_CASE("a player starts any level up to the one after their last") {
	CHECK(Game::Campaign::MayStart(Game::Campaign::tutorial, 0));
	CHECK(Game::Campaign::MayStart(1, 0));
	CHECK_FALSE(Game::Campaign::MayStart(2, 0));
	CHECK_FALSE(Game::Campaign::MayStart(72, 0));
	CHECK(Game::Campaign::MayStart(5, 19));
	CHECK(Game::Campaign::MayStart(20, 19));
	CHECK_FALSE(Game::Campaign::MayStart(21, 19));
	CHECK(Game::Campaign::MayStart(72, 72));
	CHECK(Game::Campaign::MayStart(3, 0xFFFFFFFF)); // An account that a test has made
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

namespace {
	// Two rounds of 24 levels. The planets' own bosses are on a4, b8 and so on, and in the second round the other way round.
	Campaign TwoRounds() {
		std::vector<CampaignLevel> levels;
		const std::string planets = "abcdef";
		for (int round = 0; round < 2; ++round) {
			for (int level = 0; level < 24; ++level) {
				const int world = round == 0 ? level / 4 : 5 - level / 4;
				levels.push_back({ .name = std::string(1, planets[world]) + "_" + std::to_string(level % 4 + 1) });
			}
		}
		return Campaign(std::move(levels));
	}
}

TEST_CASE("a finished level comes on a map the players know, and not on the last one again") {
	const auto campaign = TwoRounds();
	const auto first = [](size_t) -> size_t { return 0; };
	const auto last = [](size_t count) { return count - 1; };
	CHECK(campaign.DrawMap(1, "", last) == "a_1");
	CHECK(campaign.DrawMap(1, "a_1", first) == "a_1"); // There is no other
	CHECK(campaign.DrawMap(3, "", last) == "a_3");
	CHECK(campaign.DrawMap(3, "a_3", last) == "a_2");
	CHECK(campaign.DrawMap(3, "a_1", first) == "a_2");

	size_t choices = 0;
	campaign.DrawMap(48, "", [&choices](size_t count) { choices = count; return size_t { 0 }; });
	CHECK(choices == 24); // Each map once, however many rounds have it
}

TEST_CASE("a boss comes on every fourth level of a planet from where the story has them") {
	const auto campaign = TwoRounds();
	CHECK(campaign.HasPlanetBoss(4, "a_4"));
	CHECK(campaign.HasPlanetBoss(4, "a_1"));
	CHECK_FALSE(campaign.HasPlanetBoss(3, "a_4"));
	CHECK_FALSE(campaign.HasPlanetBoss(4, "c_1")); // 1-4 where the story has the boss on 3-4
	CHECK(campaign.HasPlanetBoss(12, "c_1"));
	CHECK(campaign.HasPlanetBoss(24, "c_2"));
	CHECK_FALSE(campaign.HasPlanetBoss(28, "a_1")); // The next round begins anew
	CHECK(campaign.HasPlanetBoss(48, "a_1"));
	CHECK_FALSE(campaign.HasPlanetBoss(Campaign::tutorial, "a_1"));
}

TEST_CASE("every thread rolls numbers of its own") {
	// The level is chosen on the thread of the one who asks: with the same start it was the same map after every start.
	const auto rolls = [] {
		std::vector<uint32_t> numbers;
		std::thread([&numbers] {
			for (int i = 0; i < 8; ++i) {
				numbers.push_back(utils::random::get<uint32_t>(0, 1'000'000));
			}
		}).join();
		return numbers;
	};
	CHECK(rolls() != rolls());
}
