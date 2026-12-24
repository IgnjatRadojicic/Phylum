#include <doctest/doctest.h>

#include "game/attributelimits.h"

using Game::AttributeLimits;
using Game::AttributeType;

TEST_CASE("bonuses stop at the game's limits") {
	CHECK(AttributeLimits::Final(AttributeType::AttackSpeedScale, 2.f, false) == doctest::Approx(1.5f));
	CHECK(AttributeLimits::Final(AttributeType::CooldownScale, 0.9f, false) == doctest::Approx(0.5f));
	CHECK(AttributeLimits::Final(AttributeType::ChannelTimeDecrease, 1.f, false) == doctest::Approx(0.75f));
	CHECK(AttributeLimits::Final(AttributeType::DamageReduction, 1.4f, false) == doctest::Approx(1.f));
	CHECK(AttributeLimits::Final(AttributeType::CooldownScale, -0.9f, false) == doctest::Approx(-0.9f));
	CHECK(AttributeLimits::Final(AttributeType::Strength, 900.f, false) == doctest::Approx(900.f));
}

TEST_CASE("a damage increase never lowers damage") {
	CHECK(AttributeLimits::Final(AttributeType::PhysicalDamageIncrease, -0.3f, false) == doctest::Approx(0.f));
	CHECK(AttributeLimits::Final(AttributeType::PhysicalDamageIncrease, 0.3f, false) == doctest::Approx(0.3f));
}

TEST_CASE("only an ordinary enemy grows without limit") {
	CHECK(AttributeLimits::Final(AttributeType::BodyScale, 2.f, true) == doctest::Approx(2.f));
	CHECK(AttributeLimits::Final(AttributeType::BodyScale, 2.f, false) == doctest::Approx(0.5f));
}

TEST_CASE("gear alone makes a hero at most twice as fast") {
	CHECK(AttributeLimits::Worn(AttributeType::MovementSpeedBuff, 1.6f) == doctest::Approx(1.f));
	CHECK(AttributeLimits::Final(AttributeType::MovementSpeedBuff, 1.6f, false) == doctest::Approx(1.6f));
}
