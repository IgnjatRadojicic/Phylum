#include <doctest/doctest.h>

#include "raknet/lastcast.h"

using RakNet::LastCast;

TEST_CASE("a cancel answers the ability ordered last, once") {
	LastCast cast;
	CHECK_FALSE(cast.TakeCancelled());
	cast.Ordered(254, false);
	cast.Ordered(255, false);
	const auto sequence = cast.TakeCancelled();
	REQUIRE(sequence);
	CHECK(*sequence == 255);
	CHECK_FALSE(cast.TakeCancelled());
}

TEST_CASE("a cancel has nothing to answer after a basic attack or a swap") {
	LastCast cast;
	cast.Ordered(3, false);
	cast.Ordered(4, true);
	CHECK_FALSE(cast.TakeCancelled());

	cast.Ordered(5, false);
	cast.Forget();
	CHECK_FALSE(cast.TakeCancelled());
}
