
// Include
#include <doctest/doctest.h>

#include "game/interactionuse.h"

using Game::InteractionUse;

TEST_CASE("a hero is busy with the object it uses until its script lets go") {
	InteractionUse use;
	CHECK_FALSE(use.GetTimeLeft(1, 50, 1000));

	use.Start(1, 50, 1000, 600);
	CHECK(use.GetTimeLeft(1, 50, 1000) == 600);
	CHECK(use.GetTimeLeft(1, 50, 1400) == 200);
	// Free, but the script has not counted the use yet.
	CHECK(use.GetTimeLeft(1, 50, 1600) == 0);
	CHECK_FALSE(use.GetTimeLeft(1, 50, 1600 + InteractionUse::countedAfterMs));
}

TEST_CASE("a use holds one hero and one object") {
	InteractionUse use;
	use.Start(1, 50, 1000, 600);
	CHECK_FALSE(use.GetTimeLeft(2, 50, 1100));
	CHECK_FALSE(use.GetTimeLeft(1, 51, 1100));

	use.Start(1, 51, 1100, 400);
	CHECK_FALSE(use.GetTimeLeft(1, 50, 1200));
	CHECK(use.GetTimeLeft(1, 51, 1200) == 300);
}
