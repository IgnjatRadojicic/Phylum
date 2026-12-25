// Include
#include <doctest/doctest.h>

#include "game/arenaround.h"

#include <vector>

using Game::ArenaRound;
using Game::ArenaScore;
using Event = Game::ArenaRound::Event;
using Team = Game::ArenaScore::Team;
using Squads = std::vector<Game::ArenaScore::Squad>;

namespace {
	const Squads bothAlive { { Team::First, 3, 200.f, 300.f }, { Team::Second, 3, 300.f, 300.f } };
	const Squads secondDead { { Team::First, 1, 10.f, 300.f }, { Team::Second, 0, 0.f, 300.f } };

	// Ends one round, which the first team wins, and gives the time of its end.
	uint64_t WinRound(ArenaRound& round, ArenaScore& score, uint64_t now) {
		round.Begin(now);
		now += ArenaRound::countdown;
		REQUIRE(round.Update(now, bothAlive, Team::Second, score) == Event::Fight);
		REQUIRE(round.Update(now + 1, secondDead, Team::Second, score) == Event::Over);
		return now + 1;
	}
}

TEST_CASE("The fight begins after the countdown") {
	ArenaRound round;
	ArenaScore score;
	CHECK_FALSE(round.Update(1'000'000, bothAlive, Team::First, score));
	round.Begin(1'000);
	CHECK_FALSE(round.Update(1'000 + ArenaRound::countdown - 1, secondDead, Team::First, score));
	CHECK_FALSE(round.IsFighting());
	CHECK(round.Update(1'000 + ArenaRound::countdown, bothAlive, Team::First, score) == Event::Fight);
	CHECK(round.IsFighting());
	CHECK_FALSE(round.Update(1'000 + ArenaRound::countdown, bothAlive, Team::First, score));
}

TEST_CASE("After a round they go to the lobby, after the match to the results") {
	ArenaRound round;
	ArenaScore score;
	const auto first = WinRound(round, score, 0);
	CHECK_FALSE(round.IsFighting());
	CHECK_FALSE(round.Update(first + ArenaRound::restAfterRound - 1, secondDead, Team::First, score));
	CHECK(round.Update(first + ArenaRound::restAfterRound, secondDead, Team::First, score) == Event::NextRound);
	CHECK_FALSE(round.Update(first + 1'000'000, secondDead, Team::First, score));

	const auto second = WinRound(round, score, 2'000'000);
	CHECK(score.GetWinner() == Team::First);
	CHECK_FALSE(round.Update(second + ArenaRound::restAfterRound, secondDead, Team::First, score));
	CHECK(round.Update(second + ArenaRound::restAfterMatch, secondDead, Team::First, score) == Event::ShowResults);
}

TEST_CASE("When the time is up the healthier team has won") {
	ArenaRound round;
	ArenaScore score;
	round.Begin(0);
	round.Update(ArenaRound::countdown, bothAlive, Team::First, score);
	const auto end = ArenaRound::countdown + ArenaScore::roundLength;
	CHECK_FALSE(round.Update(end - 1, bothAlive, Team::First, score));
	CHECK(round.Update(end, bothAlive, Team::First, score) == Event::Over);
	CHECK(score.GetWins(Team::Second) == 1);
	CHECK(score.GetLastWinner() == Team::Second);
	CHECK(round.GetTimeFought() == ArenaScore::roundLength);
}
