
#ifndef _RAKNET_PLANETDATA_HEADER
#define _RAKNET_PLANETDATA_HEADER

// Include
#include <cstdint>

// RakNet
namespace RakNet {
	class BitStream;

	// PlanetData
	struct PlanetData {
		uint32_t kills = 0;
		uint32_t unk = 0;

		float damageDealt { 0.f };
		float damageTaken { 0.f };
		float healingDone { 0.f };
		float healingReceived { 0.f };

		uint8_t playerIndex { 0xFF };

		void WriteTo(BitStream& stream) const;
	};
}

#endif
