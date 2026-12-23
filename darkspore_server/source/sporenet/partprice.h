
#ifndef _SPORENET_PARTPRICE_HEADER
#define _SPORENET_PARTPRICE_HEADER

// Include
#include <algorithm>
#include <cmath>
#include <cstdint>

// SporeNet
namespace SporeNet {
	// What an item of a level costs. The shop pays half of it.
	inline uint32_t PriceOfLevel(uint32_t level) {
		// itemCost_Multiplier, _LevelPower and _RoundingVal of LootPreferences.
		constexpr float base = 20.f;
		constexpr float growth = 1.03f;
		constexpr uint32_t step = 10;
		const auto price = static_cast<uint32_t>(base * std::pow(growth, static_cast<float>(level)));
		return std::max((price + step / 2) / step * step, step);
	}
}

#endif
