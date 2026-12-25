
#ifndef _QOS_PORT_HEADER
#define _QOS_PORT_HEADER

// Include
#include <cstdint>

// QoS
namespace QoS {
	// The game asks for its level on this port. On Windows it does so even when the port is taken, and with
	// the QoS server on it no level could open. (Elsewhere it notices and takes another.)
	constexpr uint16_t LevelPort = 3659;

	// The QoS server's port. Settings written before this was known name the level's.
	constexpr uint16_t PortBesideLevel(uint16_t configured) {
		return configured == LevelPort ? LevelPort + 1 : configured;
	}
}

#endif
