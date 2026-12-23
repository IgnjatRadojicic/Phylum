
#include <doctest/doctest.h>

#include "game/combatevent.h"

using namespace Game;

TEST_CASE("A heal is sent as a change below zero, which the client shows as healing") {
	const auto event = CombatEvent::Healed(1, 2, 13.6f, false, 100.f, 113.6f);
	CHECK(event.mTargetId == 1);
	CHECK(event.mSourceId == 2);
	CHECK(event.mDeltaHealth == doctest::Approx(-13.6f));
	CHECK(event.mIntegerHpChange == -13);
	CHECK(event.mFlags == CombatEventFlags::Heal);
}

TEST_CASE("The number of a heal counts only what the health bar gained") {
	CHECK(CombatEvent::Healed(1, 1, 50.f, false, 160.f, 170.f).mIntegerHpChange == -10);
	CHECK(CombatEvent::Healed(1, 1, 50.f, false, 170.f, 170.f).mIntegerHpChange == 0);
	CHECK(CombatEvent::Healed(1, 1, 0.5f, false, 99.8f, 100.3f).mIntegerHpChange == -1);
}

TEST_CASE("A critical heal says so") {
	CHECK(CombatEvent::Healed(1, 1, 5.f, true, 1.f, 6.f).mFlags == (CombatEventFlags::Heal | CombatEventFlags::Critical));
}

TEST_CASE("A revival is an event of its own, without a change in health") {
	const auto event = CombatEvent::Revived(3, 2);
	CHECK(event.mTargetId == 3);
	CHECK(event.mDeltaHealth == 0.f);
	CHECK(event.mFlags == CombatEventFlags::Resurrected);
}
