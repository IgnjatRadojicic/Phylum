// Include
#include <doctest/doctest.h>

#include "sporenet/heronumber.h"

#include <vector>

using SporeNet::HeroNumber;

TEST_CASE("A new hero's number is none that an older save counted up to") {
	uint32_t from = 0;
	uint32_t to = 0;
	const auto number = HeroNumber::Draw([&](uint32_t low, uint32_t high) { from = low; to = high; return low; }, [](uint32_t) { return false; });

	CHECK(number == from);
	CHECK(from > 100u);
	CHECK(to == 0x7FFFFFFFu); // The client reads it as a signed number, too
}

TEST_CASE("A number that a hero of the account has is drawn again") {
	const std::vector<uint32_t> rolls { 1'000'005, 1'000'005, 1'000'009 };
	size_t next = 0;
	const auto number = HeroNumber::Draw([&](uint32_t, uint32_t) { return rolls[next++]; }, [](uint32_t taken) { return taken == 1'000'005; });

	CHECK(number == 1'000'009u);
	CHECK(next == rolls.size());
}
