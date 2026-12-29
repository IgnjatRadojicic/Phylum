
// Include
#include "cashoutrules.h"

#include <algorithm>
#include <cmath>

// Game
namespace Game {
	CashOutOdds CashOutOdds::Times(float factor) const {
		// The screen shows them as percents.
		const auto times = [factor](uint32_t percent) { return std::min(static_cast<uint32_t>(std::lround(static_cast<float>(percent) * factor)), 100u); };
		return { .rare = times(rare), .epic = times(epic) };
	}

	uint32_t CashOutRules::ItemCount(uint32_t planets) {
		return std::min(planets, mostItems);
	}

	bool CashOutRules::HasDailyBonus(uint64_t lastBonus, uint64_t now) {
		// The countdown on the game's own web page (Web.package, 79200 seconds).
		constexpr uint64_t wait = 22 * 60 * 60;
		return now >= lastBonus + wait;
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
