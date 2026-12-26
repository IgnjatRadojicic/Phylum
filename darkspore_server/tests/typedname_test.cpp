// Include
#include <doctest/doctest.h>

#include "sporenet/typedname.h"

#include <array>

using SporeNet::FindTypedName;

TEST_CASE("The first word of a name is enough when it is only one player's") {
	const std::array<std::string, 3> names { "Lunar Raptor", "Hollow Gecko", "Hollowed One" };
	CHECK(FindTypedName("Hollow", names) == 1);
	CHECK(FindTypedName("hollow", names) == 1);
	CHECK(FindTypedName("Hollow Gecko", names) == 1);
	CHECK_FALSE(FindTypedName("Hol", names));
	CHECK_FALSE(FindTypedName("Gecko", names));
	CHECK_FALSE(FindTypedName("", names));
}

TEST_CASE("Of two with the same first word nobody is taken by chance") {
	const std::array<std::string, 2> names { "Hollow Gecko", "Hollow Raptor" };
	CHECK_FALSE(FindTypedName("Hollow", names));
	CHECK(FindTypedName("Hollow Raptor", names) == 1);
}

TEST_CASE("Who has just that name comes before one whose name begins with it") {
	const std::array<std::string, 2> names { "Hollow Gecko", "Hollow" };
	CHECK(FindTypedName("Hollow", names) == 1);
}
