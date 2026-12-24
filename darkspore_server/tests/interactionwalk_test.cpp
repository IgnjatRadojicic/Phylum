#include <doctest/doctest.h>

#include "game/interactionwalk.h"

using Game::InteractionWalk;

TEST_CASE("A hero uses what it walked to once, on arrival") {
	InteractionWalk walk;
	walk.Start(1, 9, 1000);
	CHECK_FALSE(walk.Arrive(1, false, 2000).has_value());
	CHECK(walk.Arrive(1, true, 3000).value_or(0) == 9);
	CHECK_FALSE(walk.Arrive(1, true, 3050).has_value());
}

TEST_CASE("Another order, or a walk without end, uses nothing") {
	InteractionWalk walk;
	walk.Start(1, 9, 1000);
	walk.Forget(1);
	CHECK_FALSE(walk.Arrive(1, true, 2000).has_value());
	walk.Start(1, 9, 1000);
	CHECK_FALSE(walk.Arrive(1, true, 1000 + InteractionWalk::timeoutMs).has_value());
	CHECK_FALSE(walk.GetTargetId(1).has_value());
}
