#include <doctest/doctest.h>

#include "game/aiopening.h"

using namespace Game;

static AIOpening Roll(float chance, float roll) {
	return AIOpening({ "nBehavior_Invisible", 1, 3 }, { "nBehavior_Wander", 2 }, 4, chance, roll);
}

TEST_CASE("an NPC starts in plain sight as often as its AI says") {
	CHECK(Roll(0.8f, 0.79f).Idle() == "nBehavior_Wander");
	CHECK(Roll(0.8f, 0.81f).Idle() == "nBehavior_Invisible");
	CHECK(Roll(0.f, 0.f).Idle() == "nBehavior_Invisible");
}

TEST_CASE("each start opens with its own ability, once") {
	auto hidden = Roll(0.8f, 0.9f);
	CHECK_FALSE(hidden.IsFighting());
	CHECK(hidden.Notice(false) == 1);
	CHECK(hidden.IsFighting());
	CHECK(hidden.Notice(false) == 0);

	CHECK(Roll(0.8f, 0.1f).Notice(false) == 2);
}

TEST_CASE("an ally's alarm has its own opening, where there is one") {
	CHECK(Roll(0.8f, 0.9f).Notice(true) == 3);
	CHECK(Roll(0.8f, 0.1f).Notice(true) == 2);
}

TEST_CASE("one that lost everyone does not start over") {
	auto opening = Roll(0.f, 0.f);
	opening.Notice(false);
	opening.LoseEveryone();
	CHECK_FALSE(opening.IsFighting());
	CHECK(opening.Idle().empty());
	CHECK(opening.Notice(false) == 4);
}

TEST_CASE("scripts can change the opening or leave it out") {
	auto changed = Roll(0.f, 0.f);
	changed.Override(9);
	CHECK(changed.Notice(true) == 9);

	auto skipped = Roll(0.f, 0.f);
	skipped.Skip();
	CHECK(skipped.IsFighting());
	CHECK(skipped.Notice(false) == 0);
}
