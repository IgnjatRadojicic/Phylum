
// Include
#include "game/facing.h"
#include "raknet/wirequaternion.h"

#include <doctest/doctest.h>

#include <cstring>

using RakNet::WireQuaternion;

namespace {
	WireQuaternion FromPacket(const float (&values)[4]) {
		WireQuaternion orientation;
		std::memcpy(&orientation, values, sizeof(orientation));
		return orientation;
	}
}

TEST_CASE("an unturned hero stays unturned") {
	const glm::quat orientation = FromPacket({ 0, 0, 0, 1 });
	const auto muzzle = orientation * glm::vec3(0.2f, 2, 0);
	CHECK(muzzle.x == doctest::Approx(0.2f));
	CHECK(muzzle.y == doctest::Approx(2));
	CHECK(muzzle.z == doctest::Approx(0));
}

TEST_CASE("the hands of a hero turned to its target are in front of it, not below it") {
	// Facing +X, as the client sent it in level 1-1.
	const glm::quat orientation = FromPacket({ 0, 0, -0.70710678f, 0.70710678f });
	const auto muzzle = orientation * glm::vec3(0, 2, 0);
	CHECK(muzzle.x == doctest::Approx(2));
	CHECK(muzzle.y == doctest::Approx(0));
	CHECK(muzzle.z == doctest::Approx(0));
	CHECK(Game::AngleBetween(orientation, *Game::OrientationFromDirection({ 1, 0, 0 })) == doctest::Approx(0).epsilon(0.001));
}
