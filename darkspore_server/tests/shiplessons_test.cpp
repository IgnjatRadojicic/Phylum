
// Include
#include <doctest/doctest.h>

#include <initializer_list>

#include "game/shiplessons.h"

using Game::ShipLessons;

TEST_CASE("One who left between two lessons goes on where they were") {
	constexpr uint32_t reported = ShipLessons::activateHero; // The last the client told the server
	CHECK(ShipLessons::StepAtLogin(reported, true, false) == ShipLessons::activateHero);
	CHECK(ShipLessons::StepAtLogin(reported, false, false) == ShipLessons::addToSquad);
	CHECK(ShipLessons::StepAtLogin(reported, false, true) == ShipLessons::goToEditor);
}

TEST_CASE("One who left a second time goes on, too") {
	CHECK(ShipLessons::StepAtLogin(ShipLessons::addToSquad, false, true) == ShipLessons::goToEditor);
	CHECK(ShipLessons::StepAtLogin(ShipLessons::goToEditor, false, false) == ShipLessons::addToSquad);
}

TEST_CASE("The tutorial and the later lessons stay as the client has them") {
	for (const uint32_t step : { 0u, 1000u, 2000u, 6000u, 6500u, 9000u, 9500u }) {
		CHECK(ShipLessons::StepAtLogin(step, false, false) == step);
		CHECK(ShipLessons::StepAtLogin(step, false, true) == step);
	}
}
