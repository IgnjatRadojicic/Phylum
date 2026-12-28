// Include
#include <doctest/doctest.h>

#include "sporenet/herocost.h"

#include <limits>

using SporeNet::HeroCost;
using SporeNet::PayForEdit;

TEST_CASE("Decoration costs DNA and gives back what was paid") {
	const auto dressed = PayForEdit({ .dna = 1000, .paid = 0 }, 300, true);
	CHECK((dressed == HeroCost { .dna = 700, .paid = 300 }));
	const auto half = PayForEdit(*dressed, -100, true);
	CHECK((half == HeroCost { .dna = 800, .paid = 200 }));
	const auto bare = PayForEdit(*half, -200, true);
	CHECK((bare == HeroCost { .dna = 1000, .paid = 0 }));
	CHECK((PayForEdit(*bare, 0, true) == bare));
}

TEST_CASE("Nobody pays more than they have") {
	CHECK_FALSE(PayForEdit({ .dna = 100, .paid = 0 }, 101, true));
	CHECK_FALSE(PayForEdit({ .dna = 100, .paid = 0 }, std::numeric_limits<int32_t>::max(), false));
	CHECK((PayForEdit({ .dna = 100, .paid = 0 }, 100, true) == HeroCost { .dna = 0, .paid = 100 }));
}

TEST_CASE("On a server no more comes back than was paid, whatever the game says") {
	constexpr auto lowest = std::numeric_limits<int32_t>::min();
	CHECK((PayForEdit({ .dna = 50, .paid = 0 }, -1'000'000, true) == HeroCost { .dna = 50, .paid = 0 }));
	CHECK((PayForEdit({ .dna = 50, .paid = 30 }, lowest, true) == HeroCost { .dna = 80, .paid = 0 }));
}

TEST_CASE("At home the game's word counts, but the sum does not run over") {
	constexpr auto most = std::numeric_limits<uint32_t>::max();
	CHECK((PayForEdit({ .dna = 50, .paid = 0 }, -500, false) == HeroCost { .dna = 550, .paid = 0 }));
	CHECK((PayForEdit({ .dna = most - 10, .paid = 0 }, -500, false) == HeroCost { .dna = most, .paid = 0 }));
}
