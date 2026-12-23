#include <doctest/doctest.h>

#include "game/simstep.h"

using namespace Game;

// Scripts yield until the step changes and add Seconds each time, as the game's own do.
static double CountedBy(uint64_t updateEveryMs, uint64_t forMs) {
	double counted = 0;
	uint64_t step = SimStep::At(0);
	for (uint64_t now = 0; now <= forMs; now += updateEveryMs) {
		if (SimStep::At(now) > step) {
			step = SimStep::At(now);
			counted += SimStep::Seconds;
		}
	}
	return counted;
}

TEST_CASE("a script that adds up steps measures real time, however often Lua is updated") {
	CHECK(CountedBy(1, 12000) == doctest::Approx(12.0));
	CHECK(CountedBy(16, 12000) == doctest::Approx(12.0).epsilon(0.01));
}

TEST_CASE("updates within one step do not count twice") {
	CHECK(SimStep::At(100) == SimStep::At(149));
	CHECK(SimStep::At(150) == SimStep::At(149) + 1);
}
