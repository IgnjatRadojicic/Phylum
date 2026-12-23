
// Include
#include "cashoutrules.h"

#include <algorithm>

// Game
namespace Game {
	uint32_t CashOutRules::ItemCount(uint32_t planets) {
		return std::min(planets, mostItems);
	}

	SporeNet::PartRarity CashOutRules::RarityOf(uint32_t roll, const CashOutOdds& odds) {
		// The highest rolls are the best.
		constexpr uint32_t highest = 100;
		if (roll + odds.epic > highest) {
			return SporeNet::PartRarity::EpicUnique;
		}
		return roll + odds.rare > highest ? SporeNet::PartRarity::RareUnique : SporeNet::PartRarity::Unique;
	}
}
