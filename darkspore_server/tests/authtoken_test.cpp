// Include
#include <doctest/doctest.h>

#include "sporenet/authtoken.h"

#include <set>

TEST_CASE("Every sign-in gets a code of its own, safe to put into an address") {
	std::set<std::string> codes;
	for (int i = 0; i < 100; ++i) {
		const auto code = SporeNet::MakeAuthToken();
		CHECK(code.size() == 32);
		CHECK(code.find_first_not_of("0123456789abcdef") == std::string::npos);
		codes.insert(code);
	}
	CHECK(codes.size() == 100);
}
