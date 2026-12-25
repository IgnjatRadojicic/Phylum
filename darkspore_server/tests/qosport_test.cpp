
#include <doctest/doctest.h>

#include "qos/port.h"

TEST_CASE("The QoS server leaves the level's port to the level") {
	CHECK(QoS::PortBesideLevel(QoS::LevelPort) == 3660);
	CHECK(QoS::PortBesideLevel(3660) == 3660);
	CHECK(QoS::PortBesideLevel(17499) == 17499);
}
