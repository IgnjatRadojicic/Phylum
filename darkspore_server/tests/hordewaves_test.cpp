// Include
#include <doctest/doctest.h>

#include "game/hordewaves.h"

using Game::HordeWaves;
using Step = HordeWaves::Step;

TEST_CASE("a horde's next wave waits for the one before") {
	HordeWaves waves(2);
	CHECK(waves.Next(false, 1000) == Step::Spawn);
	CHECK_FALSE(waves.IsLast());
	CHECK(waves.Next(true, 5000) == Step::Wait);
	CHECK(waves.Next(false, 6000) == Step::Wait);
	CHECK(waves.Next(false, 7700) == Step::Wait);
	CHECK(waves.Next(false, 7800) == Step::Spawn);
	CHECK(waves.IsLast());
	CHECK(waves.Next(true, 7900) == Step::Wait);
	CHECK(waves.Next(false, 8000) == Step::Complete);
}

TEST_CASE("a horde without waves is over at once") {
	CHECK(HordeWaves(0).Next(false, 0) == Step::Complete);
}
