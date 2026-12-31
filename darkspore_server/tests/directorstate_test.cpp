// Include
#include <doctest/doctest.h>

#include "game/directorstate.h"

using Game::DirectorState;
using Game::EncounterSituation;

TEST_CASE("without a horde or a boss the clients hear of nothing") {
	const auto state = DirectorState::Of({});
	CHECK(state == RakNet::cAIDirector {});
}

TEST_CASE("a horde says which wave is out") {
	const auto state = DirectorState::Of({ .wave = 2 });
	CHECK(state.mbHordeSpawned);
	CHECK(state.mActiveHordeWaves == 2);
	CHECK_FALSE(state.mbBossSpawned);
	CHECK_FALSE(state.mbCaptainSpawned);
}

TEST_CASE("a captain is no boss, and his horde goes on after his death") {
	EncounterSituation situation { .wave = 3, .leader = EncounterSituation::Leader { 40, true, true } };
	auto state = DirectorState::Of(situation);
	CHECK(state.mbCaptainSpawned);
	CHECK_FALSE(state.mbBossSpawned);
	CHECK(state.mBossId == 40);

	situation.leader->isUp = false;
	state = DirectorState::Of(situation);
	CHECK_FALSE(state.mbCaptainSpawned);
	CHECK(state.mbHordeSpawned);
}

TEST_CASE("a planet's boss is one until the level is won, and then too") {
	const auto state = DirectorState::Of({ .leader = EncounterSituation::Leader { 7, false, false }, .isWon = true });
	CHECK(state.mbBossSpawned);
	CHECK(state.mbBossComplete);
}

TEST_CASE("a level won without a boss starts no boss music") {
	// The tutorial: its last horde has no captain
	const auto state = DirectorState::Of({ .isWon = true });
	CHECK(state.mbBossComplete);
	CHECK_FALSE(state.mbBossSpawned);
	CHECK_FALSE(state.mbHordeSpawned);
	CHECK(state.mBossId == 0);
}
