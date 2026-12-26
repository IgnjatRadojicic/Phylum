// Include
#include <doctest/doctest.h>

#include "game/levelports.h"

#include <ostream> // MSVC needs it to print what a CHECK compares
#include <utility>

using Game::LevelPorts;

TEST_CASE("Each level has a port of its own, and the first free one is taken") {
	LevelPorts ports({ 3659, 3661 });
	auto first = ports.Take();
	const auto second = ports.Take();
	REQUIRE(first);
	REQUIRE(second);
	CHECK(first->Get() == 3659);
	CHECK(second->Get() == 3661);
	CHECK(first->GetIndex() == 0);
	CHECK(second->GetIndex() == 1);
	CHECK_FALSE(ports.Take());

	first.reset();
	const auto third = ports.Take();
	REQUIRE(third);
	CHECK(third->Get() == 3659);
}

TEST_CASE("A level's port that changes hands is free only once") {
	LevelPorts ports({ 3659 });
	auto lease = ports.Take();
	REQUIRE(lease);
	{
		const std::optional<LevelPorts::Lease> kept(std::move(*lease));
		lease.reset();
		CHECK_FALSE(ports.Take());
	}
	CHECK(ports.Take());
}

TEST_CASE("A level's port that another program has is passed over, and tried again for the next level") {
	LevelPorts ports({ 3659, 3661 });
	{
		const auto lease = ports.Take([](uint16_t port) { return port != 3659; });
		REQUIRE(lease);
		CHECK(lease->Get() == 3661);
	}
	CHECK_FALSE(ports.Take([](uint16_t) { return false; }));
	CHECK(ports.Take()->Get() == 3659);
}

TEST_CASE("The ports for levels are read from a text") {
	CHECK(LevelPorts::Parse("3659,3661,3662") == std::vector<uint16_t> { 3659, 3661, 3662 });
	CHECK(LevelPorts::Parse("3659") == std::vector<uint16_t> { 3659 });
	CHECK(LevelPorts::Parse("").empty());
	CHECK(LevelPorts::Parse("0,-1,70000,12x,3659,3659,").size() == 1);
}
