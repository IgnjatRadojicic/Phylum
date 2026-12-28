#include <doctest/doctest.h>
#include <ostream>

#include "game/jumpwatch.h"
#include "raknet/types.h"

#include <cmath>
#include <limits>

using Game::JumpWatch;

TEST_CASE("steps that the game makes by itself are no jumps, and many jumps are told together") {
	JumpWatch watch;
	CHECK_FALSE(watch.Hear(6.f, 1000));
	CHECK_FALSE(watch.Hear(JumpWatch::farthestStep, 1100));

	const auto first = watch.Hear(80.f, 2000);
	REQUIRE(first);
	CHECK(first->jumps == 1);
	CHECK(first->farthest == 80.f);

	CHECK_FALSE(watch.Hear(40.f, 3000));
	CHECK_FALSE(watch.Hear(200.f, 4000));
	CHECK_FALSE(watch.Hear(1.f, 11999));
	const auto more = watch.Hear(1.f, 12000);
	REQUIRE(more);
	CHECK(more->jumps == 2);
	CHECK(more->farthest == 200.f);
	CHECK_FALSE(watch.Hear(1.f, 30000));
}

TEST_CASE("what is missing in a packet reads as nothing, and what is no number as zero") {
	RakNet::BitStream stream;
	RakNet::Write<float>(stream, std::numeric_limits<float>::quiet_NaN());
	RakNet::Write<float>(stream, -std::numeric_limits<float>::infinity());
	RakNet::Write<float>(stream, 2.5f);
	stream.Write<uint8_t>(7);

	glm::vec3 place(1.f);
	RakNet::Read<glm::vec3>(stream, place);
	CHECK(place == glm::vec3(0.f, 0.f, 2.5f));
	bool flag = false;
	RakNet::Read<bool>(stream, flag);
	CHECK(flag);

	uint32_t missing = 0xDEAD;
	RakNet::Read<uint32_t>(stream, missing);
	CHECK(missing == 0);
}
