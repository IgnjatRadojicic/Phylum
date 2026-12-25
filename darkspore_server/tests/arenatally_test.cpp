// Include
#include <doctest/doctest.h>

#include "game/arenatally.h"

using Game::ArenaTally;

TEST_CASE("Damage and healing count for both sides of them") {
	ArenaTally tally;
	tally.Damaged(0, 1, true, 30.f);
	tally.Damaged(0, ArenaTally::nobody, true, 5.f); // Somebody's pet
	tally.Damaged(1, 1, false, 7.f);                 // An ability that costs health
	tally.Healed(1, 0, 12.f);
	const auto& players = tally.GetPlayers();
	CHECK(players[0].damageDealt == 35.f);
	CHECK(players[1].damageTaken == 37.f);
	CHECK(players[1].damageDealt == 0.f);
	CHECK(players[1].healingDealt == 12.f);
	CHECK(players[0].healingReceived == 12.f);
}

TEST_CASE("Kills count for the round and the match") {
	ArenaTally tally;
	tally.Killed(0, 1);
	tally.EndRound();
	tally.Killed(1, 0);
	tally.Killed(0, 1);
	const auto& first = tally.GetPlayers()[0];
	CHECK(first.kills == 2);
	CHECK(first.deaths == 1);
	CHECK(first.rounds[0].kills == 1);
	CHECK(first.rounds[1].kills == 1);
	CHECK(first.rounds[1].deaths == 1);
}

TEST_CASE("Only a hero's death counts, and nobody kills themselves") {
	ArenaTally tally;
	tally.Killed(0, ArenaTally::nobody);
	tally.Killed(1, 1);
	tally.Killed(ArenaTally::nobody, 1);
	CHECK(tally.GetPlayers()[0].kills == 0);
	CHECK(tally.GetPlayers()[1].kills == 0);
	CHECK(tally.GetPlayers()[1].deaths == 2);
}

TEST_CASE("The heroes of a round keep its kills, and a fourth round is no round") {
	ArenaTally tally;
	tally.Killed(0, 1);
	ArenaTally::Round heroes;
	heroes.health = { 0.5f, 0.f, 1.f };
	tally.KeepHeroes(0, heroes);
	CHECK(tally.GetPlayers()[0].rounds[0].kills == 1);
	CHECK(tally.GetPlayers()[0].rounds[0].health[0] == 0.5f);
	for (int round = 0; round < 3; ++round) { tally.EndRound(); }
	tally.Killed(0, 1);
	tally.KeepHeroes(0, heroes);
	CHECK(tally.GetPlayers()[0].kills == 2);
}

TEST_CASE("The tally knows who a player is, whatever they did") {
	ArenaTally tally;
	tally.Introduce(1, 42, 7, 2);
	tally.Introduce(ArenaTally::nobody, 43, 8, 1);
	tally.Damaged(0, 1, true, 30.f);
	tally.EndRound();
	const auto& player = tally.GetPlayers()[1];
	CHECK(player.userId == 42);
	CHECK(player.avatarId == 7);
	CHECK(player.team == 2);
	CHECK(player.damageTaken == 30.f);
	CHECK(tally.GetPlayers()[0].team == 0);
}
