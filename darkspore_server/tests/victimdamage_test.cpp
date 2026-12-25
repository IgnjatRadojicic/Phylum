
#include <doctest/doctest.h>

#include "game/victimdamage.h"

using namespace Game;

TEST_CASE("A victim without traits takes the damage as it is") {
	CHECK(VictimDamage::Apply(20.f, {}) == doctest::Approx(20.f));
}

TEST_CASE("Flat points come before the shares") {
	CHECK(VictimDamage::Apply(20.f, { .increase = 0.5f, .flat = 4.f }) == doctest::Approx(36.f));
	CHECK(VictimDamage::Apply(20.f, { .increase = 0.5f, .flat = 4.f, .typeResistance = 0.25f }) == doctest::Approx(27.f));
}

TEST_CASE("Nothing makes damage out of no damage, or a heal out of a hit") {
	CHECK(VictimDamage::Apply(0.f, { .flat = 5.f }) == 0.f);
	CHECK(VictimDamage::Apply(10.f, { .typeResistance = 3.f }) == 0.f);
	CHECK(VictimDamage::Apply(10.f, { .increase = -2.f }) == 0.f);
}

TEST_CASE("Each genesis type has its own resistance, and generic damage none") {
	CHECK(VictimDamage::ResistanceTo(DamageType::Life) == AttributeType::LifeTypeResistance);
	CHECK(VictimDamage::ResistanceTo(DamageType::Technology) == AttributeType::TechnologyTypeResistance);
	CHECK_FALSE(VictimDamage::ResistanceTo(DamageType::Generic).has_value());
}

TEST_CASE("An enemy of the hero's genesis type hits twice as hard") {
	CHECK(VictimDamage::Apply(20.f, { .isOfEnemysType = true }) == doctest::Approx(40.f));
	CHECK(VictimDamage::Apply(20.f, { .increase = 0.5f, .flat = 4.f, .isOfEnemysType = true }) == doctest::Approx(72.f));
}

TEST_CASE("Only the five genesis types can be shared") {
	CHECK(VictimDamage::IsSameType(0, 0));
	CHECK(VictimDamage::IsSameType(4, 4));
	CHECK_FALSE(VictimDamage::IsSameType(1, 2));
	CHECK_FALSE(VictimDamage::IsSameType(5, 5));
}
