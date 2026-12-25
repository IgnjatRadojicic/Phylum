// Include
#include <doctest/doctest.h>

#include "game/partystrength.h"

#include <initializer_list>

namespace PartyStrength = Game::PartyStrength;

TEST_CASE("Alone, enemies are as their data says") {
	CHECK(PartyStrength::Health(1, 1.f) == 1.f);
	CHECK(PartyStrength::Damage(1) == 1.f);
}

TEST_CASE("Every further player adds an enemy's health once more") {
	CHECK(PartyStrength::Health(2, 1.f) == 2.f);
	CHECK(PartyStrength::Health(4, 1.f) == 4.f);
	CHECK(PartyStrength::Health(3, 0.25f) == 1.5f);
	CHECK(PartyStrength::Health(4, 0.f) == 1.f); // Pipes and plants
}

TEST_CASE("Enemies hit harder for a party") {
	CHECK(PartyStrength::Damage(2) == doctest::Approx(1.4f));
	CHECK(PartyStrength::Damage(4) == doctest::Approx(2.2f));
}

TEST_CASE("A number of players there cannot be changes nothing") {
	for (const size_t players : std::initializer_list<size_t> { 0, 5 }) {
		CHECK(PartyStrength::Health(players, 1.f) == 1.f);
		CHECK(PartyStrength::Damage(players) == 1.f);
	}
}
