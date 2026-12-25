#include <doctest/doctest.h>

#include "raknet/lastcast.h"

using RakNet::LastCast;

TEST_CASE("every cancel answers the ability ordered last") {
	LastCast cast;
	CHECK_FALSE(cast.GetCancelled());
	cast.Ordered(254, false);
	cast.Ordered(255, false);
	CHECK(cast.GetCancelled() == 255);
	CHECK(cast.GetCancelled() == 255);
}

TEST_CASE("a cancel has nothing to answer after a basic attack") {
	LastCast cast;
	cast.Ordered(3, false);
	cast.Ordered(4, true);
	CHECK_FALSE(cast.GetCancelled());
}
