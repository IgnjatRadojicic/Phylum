
#include <doctest/doctest.h>

#include "game/controlfatigue.h"

using namespace Game;

namespace {
	constexpr uint32_t target = 10;
	constexpr uint32_t stun = 0x40;
	constexpr uint32_t slow = 0x2;
	constexpr uint32_t root = 0x1;
}

TEST_CASE("each control in a row holds shorter, and then the target is immune") {
	ControlFatigue fatigue;
	uint64_t now = 1000;
	for (const float share : { 1.f, 0.5f, 0.25f }) {
		CHECK_FALSE(fatigue.IsImmune(target, ControlKind::Disables, now));
		CHECK(fatigue.NextShare(target, ControlKind::Disables, now) == share);
		fatigue.Landed(target, ControlKind::Disables, now);
		now += 14000;
	}
	CHECK(fatigue.IsImmune(target, ControlKind::Disables, now));
}

TEST_CASE("fifteen seconds after the last one it starts afresh") {
	ControlFatigue fatigue;
	for (int i = 0; i < 3; ++i) {
		fatigue.Landed(target, ControlKind::Disables, 1000);
	}
	CHECK(fatigue.IsImmune(target, ControlKind::Disables, 15999));
	CHECK_FALSE(fatigue.IsImmune(target, ControlKind::Disables, 16000));
	CHECK(fatigue.NextShare(target, ControlKind::Disables, 16000) == 1.f);
}

TEST_CASE("the kinds and the targets are counted apart") {
	ControlFatigue fatigue;
	fatigue.Landed(target, ControlKind::Disables, 1000);
	CHECK(fatigue.NextShare(target, ControlKind::Hampers, 1000) == 1.f);
	CHECK(fatigue.NextShare(target + 1, ControlKind::Disables, 1000) == 1.f);

	fatigue.Forget(target);
	CHECK(fatigue.NextShare(target, ControlKind::Disables, 1000) == 1.f);
}

TEST_CASE("a stun and a root wear off, a slow does not") {
	CHECK(ControlKindOf(stun) == ControlKind::Disables);
	CHECK(ControlKindOf(root) == ControlKind::Hampers);
	CHECK(ControlKindOf(root | stun) == ControlKind::Disables);
	CHECK_FALSE(ControlKindOf(slow).has_value());
}
