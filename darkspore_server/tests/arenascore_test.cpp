// Include
#include <doctest/doctest.h>

#include "game/arenascore.h"

#include <vector>

using Game::ArenaScore;
using Team = Game::ArenaScore::Team;
using Squads = std::vector<Game::ArenaScore::Squad>;

TEST_CASE("A round goes on while both teams have a living hero") {
	const Squads squads { { Team::First, 1, 10.f, 300.f }, { Team::First, 0, 0.f, 300.f }, { Team::Second, 3, 300.f, 300.f } };
	CHECK_FALSE(ArenaScore::FindSurvivor(squads, Team::First));
}

TEST_CASE("The team that has a hero left wins the round") {
	const Squads squads { { Team::First, 0, 0.f, 300.f }, { Team::Second, 1, 1.f, 300.f } };
	CHECK(ArenaScore::FindSurvivor(squads, Team::First) == Team::Second);
}

TEST_CASE("The coin decides when the last heroes die together") {
	const Squads squads { { Team::First, 0, 0.f, 300.f }, { Team::Second, 0, 0.f, 300.f } };
	CHECK(ArenaScore::FindSurvivor(squads, Team::First) == Team::First);
	CHECK(ArenaScore::FindSurvivor(squads, Team::Second) == Team::Second);
}

TEST_CASE("When the time is up living heroes count before health") {
	const Squads squads { { Team::First, 2, 20.f, 300.f }, { Team::Second, 1, 100.f, 300.f } };
	CHECK(ArenaScore::JudgeByTime(squads, Team::Second) == Team::First);
}

TEST_CASE("With as many heroes alive the larger share of health wins, not the larger number") {
	const Squads squads { { Team::First, 2, 200.f, 1000.f }, { Team::Second, 2, 150.f, 300.f } };
	CHECK(ArenaScore::JudgeByTime(squads, Team::First) == Team::Second);
}

TEST_CASE("A complete tie is decided by the coin") {
	const Squads squads { { Team::First, 1, 50.f, 100.f }, { Team::Second, 1, 150.f, 300.f } };
	CHECK(ArenaScore::JudgeByTime(squads, Team::First) == Team::First);
	CHECK(ArenaScore::JudgeByTime(squads, Team::Second) == Team::Second);
}

TEST_CASE("Two rounds win the match, and nothing counts after that") {
	ArenaScore score;
	score.EndRound(Team::First);
	score.EndRound(Team::Second);
	CHECK(score.GetRound() == 2);
	CHECK_FALSE(score.GetWinner());
	score.EndRound(Team::Second);
	CHECK(score.GetWinner() == Team::Second);
	score.EndRound(Team::First);
	CHECK(score.GetWins(Team::First) == 1);
	CHECK(score.GetRound() == 3);
}
