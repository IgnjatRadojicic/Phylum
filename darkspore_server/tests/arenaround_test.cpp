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
		round.Begin(now, score);
		now += ArenaRound::usualCountdown;
		REQUIRE(round.Update(now, bothAlive, Team::Second, score) == Event::Fight);
		REQUIRE(round.Update(now + 1, secondDead, Team::Second, score) == Event::Over);
		return now + 1;
	}
}

TEST_CASE("The fight begins after the countdown") {
	ArenaRound round;
	ArenaScore score;
	CHECK_FALSE(round.Update(1'000'000, bothAlive, Team::First, score));
	round.Begin(1'000, score);
	CHECK_FALSE(round.Update(1'000 + ArenaRound::usualCountdown - 1, secondDead, Team::First, score));
	CHECK_FALSE(round.IsFighting());
	CHECK(round.Update(1'000 + ArenaRound::usualCountdown, bothAlive, Team::First, score) == Event::Fight);
	CHECK(round.IsFighting());
	CHECK_FALSE(round.Update(1'000 + ArenaRound::usualCountdown, bothAlive, Team::First, score));
}

TEST_CASE("After a round they go to the lobby, after the match to the results") {
	ArenaRound round;
	ArenaScore score;
	const auto first = WinRound(round, score, 0);
	CHECK_FALSE(round.IsFighting());
	CHECK_FALSE(round.Update(first + ArenaRound::usualRest - 1, secondDead, Team::First, score));
	CHECK(round.Update(first + ArenaRound::usualRest, secondDead, Team::First, score) == Event::NextRound);
	CHECK_FALSE(round.Update(first + 1'000'000, secondDead, Team::First, score));

	const auto second = WinRound(round, score, 2'000'000);
	CHECK(score.GetWinner() == Team::First);
	CHECK_FALSE(round.Update(second + ArenaRound::usualRest, secondDead, Team::First, score));
	CHECK(round.Update(second + ArenaRound::restAfterMatch, secondDead, Team::First, score) == Event::ShowResults);
}

TEST_CASE("When the time is up the healthier team has won") {
	ArenaRound round;
	ArenaScore score;
	round.Begin(0, score);
	round.Update(ArenaRound::usualCountdown, bothAlive, Team::First, score);
	const auto end = ArenaRound::usualCountdown + ArenaScore::roundLength;
	CHECK_FALSE(round.Update(end - 1, bothAlive, Team::First, score));
	CHECK(round.Update(end, bothAlive, Team::First, score) == Event::Over);
	CHECK(score.GetWins(Team::Second) == 1);
	CHECK(score.GetLastWinner() == Team::Second);
	CHECK(round.GetTimeFought() == ArenaScore::roundLength);
}

TEST_CASE("A team that has left loses the match at once, in the countdown and in the fight") {
	for (const uint64_t time : { uint64_t { 1 }, ArenaRound::usualCountdown + 1 }) {
		ArenaRound round;
		ArenaScore score;
		round.Begin(0, score);
		round.Update(ArenaRound::usualCountdown <= time ? ArenaRound::usualCountdown : 0, bothAlive, Team::First, score);
		score.GiveUp(Team::First);
		CHECK(round.Update(time, bothAlive, Team::First, score) == Event::Over);
		CHECK_FALSE(round.IsFighting());
		CHECK(score.GetWinner() == Team::Second);
		CHECK(score.GetLastWinner() == Team::Second);
		CHECK(round.Update(time + ArenaRound::restAfterMatch, bothAlive, Team::First, score) == Event::ShowResults);
	}
}

TEST_CASE("Given up between two rounds, the results come instead of the next one") {
	ArenaRound round;
	ArenaScore score;
	const auto over = WinRound(round, score, 0);
	score.GiveUp(Team::Second);
	CHECK(round.Update(over + ArenaRound::usualRest, secondDead, Team::First, score) == Event::ShowResults);

	ArenaRound next;
	next.Begin(5, score);
	CHECK(next.Update(5, secondDead, Team::First, score) == Event::ShowResults);
}

TEST_CASE("A match that is won cannot be given up") {
	ArenaScore score;
	score.EndRound(Team::First);
	score.EndRound(Team::First);
	score.GiveUp(Team::First);
	CHECK(score.GetWinner() == Team::First);
	CHECK(score.GetWins(Team::Second) == 0);
}

TEST_CASE("The clock stands in the countdown, runs in the fight and stops with it") {
	ArenaRound round;
	ArenaScore score;
	CHECK(round.GetClock(1'000) == 0);
	round.Begin(1'000, score);
	CHECK(round.GetClock(5'000) == 0);
	const auto start = 1'000 + ArenaRound::usualCountdown;
	round.Update(start, bothAlive, Team::First, score);
	CHECK(round.GetClock(start) == 0);
	CHECK(round.GetClock(start + 4'000) == 4'000);
	round.Update(start + 6'000, secondDead, Team::First, score);
	CHECK(round.GetClock(start + 9'000) == 6'000);
	round.Begin(start + 20'000, score);
	CHECK(round.GetClock(start + 21'000) == 0);
}
