// Include
#include <doctest/doctest.h>

#include "game/partysteps.h"

using Game::PartySteps;
using Step = Game::PartySteps::Step;

namespace {
	// The match is at this step, with one player who took the ones before.
	PartySteps At(Step awaited) {
		PartySteps steps;
		for (const auto step : { Step::Connected, Step::SquadChosen, Step::LevelLoaded, Step::InLevel }) {
			if (step == awaited) {
				break;
			}
			steps.Reach(step, 0, 0);
			steps.TakeComplete(step, 0b1);
		}
		return steps;
	}
}

TEST_CASE("One player waits for nobody") {
	PartySteps steps;
	CHECK_FALSE(steps.TakeComplete(Step::Connected, 0b1));
	steps.Reach(Step::Connected, 0, 0);
	CHECK(steps.TakeComplete(Step::Connected, 0b1));
	CHECK_FALSE(steps.TakeComplete(Step::Connected, 0b1));
}

TEST_CASE("The party goes on with its last player") {
	auto steps = At(Step::LevelLoaded);
	steps.Reach(Step::LevelLoaded, 2, 0);
	steps.Reach(Step::LevelLoaded, 2, 0);
	CHECK_FALSE(steps.TakeComplete(Step::LevelLoaded, 0b101));
	CHECK_FALSE(steps.Reach(Step::SquadChosen, 0, 0)); // Another step
	CHECK_FALSE(steps.TakeComplete(Step::LevelLoaded, 0b101));
	steps.Reach(Step::LevelLoaded, 0, 0);
	CHECK(steps.TakeComplete(Step::LevelLoaded, 0b101));
}

TEST_CASE("Everybody takes the step again on the next planet") {
	auto steps = At(Step::SquadChosen);
	for (int planet = 0; planet < 2; ++planet) {
		steps.Reach(Step::SquadChosen, 0, 0);
		CHECK_FALSE(steps.TakeComplete(Step::SquadChosen, 0b11));
		steps.Reach(Step::SquadChosen, 1, 0);
		CHECK(steps.TakeComplete(Step::SquadChosen, 0b11));
		for (const auto step : { Step::LevelLoaded, Step::InLevel }) {
			CHECK(steps.Reach(step, 0, 0));
			CHECK(steps.TakeComplete(step, 0b1));
		}
	}
}

TEST_CASE("Nobody waits for a player who left") {
	auto steps = At(Step::SquadChosen);
	steps.Reach(Step::SquadChosen, 0, 0);
	steps.Forget(1);
	CHECK(steps.TakeComplete(Step::SquadChosen, 0b1));

	steps = At(Step::SquadChosen);
	steps.Reach(Step::SquadChosen, 0, 0);
	steps.Reach(Step::SquadChosen, 1, 0);
	steps.Forget(0);
	CHECK_FALSE(steps.TakeComplete(Step::SquadChosen, 0b11)); // Who takes the place chooses for themselves
	CHECK_FALSE(steps.TakeComplete(Step::SquadChosen, 0));
}

TEST_CASE("Who keeps the others waiting is late after two minutes") {
	auto steps = At(Step::SquadChosen);
	CHECK(steps.GetLate(Step::SquadChosen, 0b111, 1'000'000) == 0); // Nobody waits yet
	steps.Reach(Step::SquadChosen, 1, 5'000);
	steps.Reach(Step::SquadChosen, 0, 90'000); // Counted from the first
	CHECK(steps.GetLate(Step::SquadChosen, 0b111, 5'000 + Game::Countdown::length - 1) == 0);
	CHECK(steps.GetLate(Step::SquadChosen, 0b111, 5'000 + Game::Countdown::length) == 0b100);
	CHECK(steps.GetLate(Step::LevelLoaded, 0b111, 1'000'000) == 0);
	CHECK(steps.GetMissing(Step::SquadChosen, 0b111) == 0b100);
	CHECK(steps.TakeWarning(Step::SquadChosen, 0b111, 5'000 + Game::Countdown::length - 90'000) == 90);
	CHECK_FALSE(steps.TakeWarning(Step::SquadChosen, 0b011, 1'000'000)); // Nobody is missing

	// Without them it goes on, and the next time counts anew.
	steps.Forget(2);
	CHECK(steps.TakeComplete(Step::SquadChosen, 0b011));
	steps.Reach(Step::LevelLoaded, 0, 500'000);
	CHECK(steps.GetLate(Step::LevelLoaded, 0b011, 500'001) == 0);
}

TEST_CASE("One player alone is never late") {
	PartySteps steps;
	CHECK(steps.GetLate(Step::SquadChosen, 0b1, 1'000'000) == 0);
}

TEST_CASE("One who is ready is seen until all are") {
	auto steps = At(Step::SquadChosen);
	CHECK_FALSE(steps.HasAnyReached(Step::SquadChosen, 0b11));
	steps.Reach(Step::SquadChosen, 1, 0);
	CHECK(steps.HasAnyReached(Step::SquadChosen, 0b11));
	CHECK_FALSE(steps.HasAnyReached(Step::SquadChosen, 0b01));
	steps.Reach(Step::SquadChosen, 0, 0);
	CHECK(steps.TakeComplete(Step::SquadChosen, 0b11));
	CHECK_FALSE(steps.HasAnyReached(Step::SquadChosen, 0b11));
}

TEST_CASE("A squad chosen while a friend still connects is kept") {
	PartySteps steps;
	steps.Reach(Step::Connected, 0, 0);
	CHECK(steps.Reach(Step::SquadChosen, 0, 0));
	CHECK_FALSE(steps.TakeComplete(Step::SquadChosen, 0b1)); // One step after the other
	CHECK_FALSE(steps.TakeComplete(Step::Connected, 0b11));
	CHECK_FALSE(steps.HasBegun());

	// The friend gives up
	CHECK(steps.TakeComplete(Step::Connected, 0b1));
	CHECK(steps.HasBegun());
	CHECK(steps.TakeComplete(Step::SquadChosen, 0b1));
}

TEST_CASE("A step out of turn starts no clock for the others") {
	auto steps = At(Step::LevelLoaded);
	for (const auto step : { Step::Connected, Step::SquadChosen, Step::InLevel }) {
		CHECK_FALSE(steps.Reach(step, 1, 0));
		CHECK(steps.GetLate(step, 0b11, 1'000'000) == 0);
	}
}
