#include <doctest/doctest.h>

#include "game/squadsharing.h"

#include <vector>

using namespace Game;
using Reserves = std::vector<SquadSharing::Reserve>;

TEST_CASE("healing past full goes to the reserves in equal parts") {
	Reserves reserves { { 50, 200 }, { 100, 200 } };
	SquadSharing::Heal(reserves, 40);
	CHECK(reserves[0].health == doctest::Approx(70));
	CHECK(reserves[1].health == doctest::Approx(120));
}

TEST_CASE("what one reserve has no room for goes to the other") {
	Reserves reserves { { 50, 200 }, { 195, 200 } };
	SquadSharing::Heal(reserves, 40);
	CHECK(reserves[0].health == doctest::Approx(85));
	CHECK(reserves[1].health == doctest::Approx(200));
	SquadSharing::Heal(reserves, 1000);
	CHECK(reserves[0].health == doctest::Approx(200));
}

TEST_CASE("damage is split between the hero and the reserves") {
	Reserves reserves { { 100, 200 }, { 100, 200 } };
	CHECK(SquadSharing::Hurt(reserves, 30) == doctest::Approx(10));
	CHECK(reserves[0].health == doctest::Approx(90));
	CHECK(reserves[1].health == doctest::Approx(90));
}

TEST_CASE("a reserve is not killed by shared damage, and the hero takes the rest") {
	Reserves reserves { { 6, 200 } };
	CHECK(SquadSharing::Hurt(reserves, 30) == doctest::Approx(25));
	CHECK(reserves[0].health == doctest::Approx(1));
	CHECK(SquadSharing::Hurt({}, 30) == doctest::Approx(30));
}
