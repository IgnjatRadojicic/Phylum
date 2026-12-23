#include <doctest/doctest.h>

#include "game/teleporterroute.h"

using namespace Game;

namespace {
	const TeleporterEnd from { { 1, 2, 3 }, 180 };
	const TeleporterEnd to { { 4, 5, 6 }, -90 };
}

TEST_CASE("a tunnel is told its exit, its entrance and how both are turned") {
	const auto route = TeleporterRoute::Through("TunnelTeleporter_OnEnter", from, to);
	REQUIRE(route);
	CHECK(route->modifier == "TunnelTeleporterModifier");
	REQUIRE(route->properties.size() == 8);
	CHECK(std::vector<float>(route->properties.begin(), route->properties.begin() + 6) == std::vector<float> { 4, 5, 6, 1, 2, 3 });
	CHECK(route->properties[6] == doctest::Approx(3.14159f));
	CHECK(route->properties[7] == doctest::Approx(-1.5708f));
}

TEST_CASE("the other teleporters are told only where to") {
	const std::vector<float> destination { 4, 5, 6 };
	const auto plain = TeleporterRoute::Through("Teleporter_OnEnter", from, to);
	REQUIRE(plain);
	CHECK(plain->modifier == "TeleporterModifier");
	CHECK(plain->properties == destination);

	const auto gate = TeleporterRoute::Through("HordeGateTeleporter_OnEnter", from, to);
	REQUIRE(gate);
	CHECK(gate->modifier == "HordeGateTeleporter");
	CHECK(gate->properties == destination);
}

TEST_CASE("a trigger that is no teleporter leads nowhere") {
	CHECK_FALSE(TeleporterRoute::Through("AudioTrigger_OnEnter", from, to));
	CHECK_FALSE(TeleporterRoute::Through("", from, to));
}
