// Include
#include <doctest/doctest.h>

#include "game/hordewaves.h"

#include <initializer_list>

using Game::HordeWaves;
using Step = HordeWaves::Step;

TEST_CASE("a horde's next wave waits for the one before") {
	HordeWaves waves(2, 50.f, 0.f);
	CHECK(waves.Next(false, 1000) == Step::Spawn);
	CHECK(waves.Next(true, 5000) == Step::Wait);
	CHECK(waves.Next(false, 6000) == Step::Wait);
	CHECK(waves.Next(false, 7700) == Step::Wait);
	CHECK(waves.Next(false, 7800) == Step::Spawn);
	CHECK(waves.Next(true, 7900) == Step::Wait);
	CHECK(waves.Next(false, 8000) == Step::Complete);
}

TEST_CASE("a captain comes with the last wave but one") {
	HordeWaves waves(4, 150.f, 21.f);
	uint64_t now = 0;
	uint32_t number = 0;
	for (const bool isCaptains : { false, false, true, false }) {
		CHECK(waves.Next(false, now += 10000) == Step::Spawn);
		CHECK(waves.IsCaptains() == isCaptains);
		CHECK(waves.GetNumber() == ++number);
		waves.Next(true, now += 10);
		waves.Next(false, now += 10);
	}
}

TEST_CASE("only the last wave is the last") {
	HordeWaves waves(3, 150.f, 0.f);
	uint64_t now = 0;
	for (const bool isLast : { false, false, true }) {
		CHECK(waves.Next(false, now += 10000) == Step::Spawn);
		CHECK(waves.IsLast() == isLast);
		waves.Next(true, now += 10);
		waves.Next(false, now += 10);
	}
}

TEST_CASE("a horde without waves is over at once") {
	CHECK(HordeWaves(0, 50.f, 0.f).Next(false, 0) == Step::Complete);
}

TEST_CASE("each wave after the first is stronger by the ramp") {
	HordeWaves waves(3, 150.f, 21.f);
	uint64_t now = 0;
	for (const float challenge : { 150.f, 171.f, 192.f }) {
		CHECK(waves.Next(false, now += 10000) == Step::Spawn);
		CHECK(waves.GetChallenge() == challenge);
		CHECK(waves.Next(true, now += 10000) == Step::Wait);
		CHECK(waves.GetChallenge() == challenge);
		waves.Next(false, now += 10);
	}
}
