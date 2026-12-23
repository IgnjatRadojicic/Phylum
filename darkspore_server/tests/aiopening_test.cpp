#include <doctest/doctest.h>

#include "game/aiopening.h"

using namespace Game;

static AIOpening Roll(float chance, float roll) {
	return AIOpening({ "nBehavior_Invisible", 1 }, { "nBehavior_Wander", 2 }, chance, roll);
}

TEST_CASE("an NPC starts in plain sight as often as its AI says") {
	CHECK(Roll(0.8f, 0.79f).Idle() == "nBehavior_Wander");
	CHECK(Roll(0.8f, 0.81f).Idle() == "nBehavior_Invisible");
	CHECK(Roll(0.f, 0.f).Idle() == "nBehavior_Invisible");
}

TEST_CASE("each start opens with its own ability") {
	auto hidden = Roll(0.8f, 0.9f);
	CHECK_FALSE(hidden.HasNoticed());
	CHECK(hidden.Notice() == 1);
	CHECK(hidden.HasNoticed());

	auto inSight = Roll(0.8f, 0.1f);
	CHECK(inSight.Notice() == 2);
}
