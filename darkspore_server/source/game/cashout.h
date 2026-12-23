
#ifndef _GAME_CASHOUT_HEADER
#define _GAME_CASHOUT_HEADER

// Include
#include "cashoutrules.h"

#include "sporenet/part.h"

#include <array>
#include <cstdint>
#include <vector>

// Predefined
namespace RakNet {
	class BitStream;
}

// Game
namespace Game {
	// CashOutData
	// What a player takes home, for the screen after the results.
	struct CashOutData {
		struct Item {
			SporeNet::Part part;
			uint32_t roll = 0;
		};

		struct PlayerReward {
			uint32_t dna = 0;
			uint32_t startXp = 0;
			uint32_t finalXp = 0;
			uint32_t goldMedals = 0;
			uint32_t silverMedals = 0;
			uint32_t bronzeMedals = 0;
			CashOutOdds odds;
			bool hasDailyBonus = false;
			// The client takes a player without an item for nobody (0x407ec9), and its screen hangs.
			std::vector<Item> items;
		};

		uint32_t planetsCompleted = 0;
		std::array<PlayerReward, 4> players {};

		void WriteTo(RakNet::BitStream& stream) const;
	};
}

#endif
