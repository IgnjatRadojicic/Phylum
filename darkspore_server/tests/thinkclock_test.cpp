// Include
#include <doctest/doctest.h>

#include "game/cooldowntable.h"
#include "game/thinkclock.h"

using Game::CooldownTable;
using Game::ThinkClock;

namespace {
	constexpr uint64_t start = 10000;
	constexpr uint32_t punch = 7;
}

TEST_CASE("an enemy chooses every 250 ms") {
	ThinkClock clock;
	const CooldownTable cooldowns;
	CHECK(clock.IsTime(start, false, cooldowns));
	CHECK_FALSE(clock.IsTime(start + 50, false, cooldowns));
	CHECK_FALSE(clock.IsTime(start + 200, false, cooldowns));
	CHECK(clock.IsTime(start + 250, false, cooldowns));
}

TEST_CASE("it chooses at once when a cooldown has ended, and only once for it") {
	ThinkClock clock;
	CooldownTable cooldowns;
	cooldowns.Start(punch, start, 100);
	CHECK(clock.IsTime(start, false, cooldowns));
	CHECK_FALSE(clock.IsTime(start + 50, false, cooldowns));
	CHECK(clock.IsTime(start + 100, false, cooldowns));
	CHECK_FALSE(clock.IsTime(start + 150, false, cooldowns));
}

TEST_CASE("the wait between two abilities counts as a cooldown") {
	ThinkClock clock;
	CooldownTable cooldowns;
	cooldowns.StartShared(start, 100);
	CHECK(clock.IsTime(start, false, cooldowns));
	CHECK_FALSE(clock.IsTime(start + 50, false, cooldowns));
	CHECK(clock.IsTime(start + 100, false, cooldowns));
}

TEST_CASE("it chooses at once when its cast is over") {
	ThinkClock clock;
	const CooldownTable cooldowns;
	CHECK(clock.IsTime(start, false, cooldowns));
	CHECK_FALSE(clock.IsTime(start + 50, true, cooldowns));
	CHECK(clock.IsTime(start + 100, false, cooldowns));
	CHECK_FALSE(clock.IsTime(start + 150, false, cooldowns));
}

TEST_CASE("one that something else controls waits a moment after it, whatever has ended") {
	ThinkClock clock;
	CooldownTable cooldowns;
	cooldowns.Start(punch, start, 100);
	CHECK(clock.IsTime(start, true, cooldowns));
	clock.Hold(start + 50);
	CHECK_FALSE(clock.IsTime(start + 100, false, cooldowns));
	CHECK_FALSE(clock.IsTime(start + 250, false, cooldowns));
	CHECK(clock.IsTime(start + 300, false, cooldowns));
}
