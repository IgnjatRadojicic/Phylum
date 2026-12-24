// Include
#include <doctest/doctest.h>

#include "game/partysteps.h"

using Game::PartySteps;
using Step = Game::PartySteps::Step;

TEST_CASE("One player waits for nobody") {
	PartySteps steps;
	CHECK_FALSE(steps.TakeComplete(Step::Connected, 0b1));
	steps.Reach(Step::Connected, 0);
	CHECK(steps.TakeComplete(Step::Connected, 0b1));
	CHECK_FALSE(steps.TakeComplete(Step::Connected, 0b1));
}

TEST_CASE("The party goes on with its last player") {
	PartySteps steps;
	steps.Reach(Step::LevelLoaded, 2);
	steps.Reach(Step::LevelLoaded, 2);
	CHECK_FALSE(steps.TakeComplete(Step::LevelLoaded, 0b101));
	steps.Reach(Step::SquadChosen, 0); // Another step
	CHECK_FALSE(steps.TakeComplete(Step::LevelLoaded, 0b101));
	steps.Reach(Step::LevelLoaded, 0);
	CHECK(steps.TakeComplete(Step::LevelLoaded, 0b101));
}

TEST_CASE("Everybody takes the step again on the next planet") {
	PartySteps steps;
	for (int planet = 0; planet < 2; ++planet) {
		steps.Reach(Step::SquadChosen, 0);
		CHECK_FALSE(steps.TakeComplete(Step::SquadChosen, 0b11));
		steps.Reach(Step::SquadChosen, 1);
		CHECK(steps.TakeComplete(Step::SquadChosen, 0b11));
	}
}

TEST_CASE("Nobody waits for a player who left") {
	PartySteps steps;
	steps.Reach(Step::SquadChosen, 0);
	steps.Forget(1);
	CHECK(steps.TakeComplete(Step::SquadChosen, 0b1));

	steps.Reach(Step::SquadChosen, 0);
	steps.Reach(Step::SquadChosen, 1);
	steps.Forget(0);
	CHECK_FALSE(steps.TakeComplete(Step::SquadChosen, 0b11)); // Who takes the place chooses for themselves
	CHECK_FALSE(steps.TakeComplete(Step::SquadChosen, 0));
}
