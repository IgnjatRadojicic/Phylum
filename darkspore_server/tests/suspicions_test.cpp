
// Include
#include "game/suspicions.h"

#include <doctest/doctest.h>

using Game::Suspicion;
using Game::Suspicions;

TEST_CASE("What looks wrong is told once, and only when it lasts") {
	Suspicions suspicions;
	const std::vector<Suspicion> lost { { "lost", 7, 2 } };
	CHECK(suspicions.Confirm(lost).empty());
	const auto confirmed = suspicions.Confirm(lost);
	REQUIRE(confirmed.size() == 1);
	CHECK(confirmed.front().object == 7);
	CHECK(suspicions.Confirm(lost).empty());
}

TEST_CASE("A moment in order starts the count again") {
	Suspicions suspicions;
	const std::vector<Suspicion> lost { { "lost", 7, 2 } };
	CHECK(suspicions.Confirm(lost).empty());
	CHECK(suspicions.Confirm({}).empty());
	CHECK(suspicions.Confirm(lost).empty());
	// Another object, or another rule about the same one, counts for itself.
	CHECK(suspicions.Confirm({ { "lost", 8, 2 }, { "hurt", 7, 2 } }).empty());
}
