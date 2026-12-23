
// Include
#include "game/overdrive.h"

#include <doctest/doctest.h>

using Game::Overdrive;

namespace {
	float SecondsUntilEmpty(Overdrive& overdrive, float durationIncrease) {
		float seconds = 0;
		while (overdrive.IsActive() && seconds < 100) {
			overdrive.Drain(0.05f, durationIncrease);
			seconds += 0.05f;
		}
		return seconds;
	}
}

TEST_CASE("Overdrive starts only from a full bar") {
	Overdrive overdrive;
	CHECK_FALSE(overdrive.Start());
	overdrive.AddCharge(Overdrive::Capacity - 1, 0);
	CHECK_FALSE(overdrive.CanStart());
	overdrive.AddCharge(5, 0);
	CHECK(overdrive.GetEnergy() == Overdrive::Capacity);
	CHECK(overdrive.Start());
	CHECK(overdrive.IsActive());
	CHECK_FALSE(overdrive.Start());
}

TEST_CASE("a full bar lasts six seconds and then ends the Overdrive") {
	Overdrive overdrive;
	overdrive.Fill();
	overdrive.Start();
	CHECK(SecondsUntilEmpty(overdrive, 0) == doctest::Approx(6).epsilon(0.02));
	CHECK(overdrive.GetEnergy() == 0);
	CHECK_FALSE(overdrive.CanStart());
}

TEST_CASE("OverdriveDuration slows the drain, and never stops it") {
	Overdrive longer;
	longer.Fill();
	longer.Start();
	CHECK(SecondsUntilEmpty(longer, 0.5f) == doctest::Approx(12).epsilon(0.02));

	Overdrive endless;
	endless.Fill();
	endless.Start();
	CHECK(SecondsUntilEmpty(endless, 1) < 100);
}

TEST_CASE("OverdriveBuildup makes a kill worth more, also while it runs") {
	Overdrive overdrive;
	overdrive.AddCharge(10, 1.5f);
	CHECK(overdrive.GetEnergy() == doctest::Approx(25));
	overdrive.AddCharge(10, -2);
	CHECK(overdrive.GetEnergy() == doctest::Approx(25));

	overdrive.Fill();
	overdrive.Start();
	overdrive.Drain(3, 0);
	overdrive.AddCharge(20, 0);
	CHECK(overdrive.GetEnergy() == doctest::Approx(230));
}

TEST_CASE("a bar that is not running does not drain") {
	Overdrive overdrive;
	overdrive.AddCharge(100, 0);
	CHECK_FALSE(overdrive.Drain(10, 0));
	CHECK(overdrive.GetEnergy() == 100);
}
