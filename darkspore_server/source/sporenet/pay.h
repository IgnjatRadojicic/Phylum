
#ifndef _SPORENET_PAY_HEADER
#define _SPORENET_PAY_HEADER

// Include
#include <algorithm>
#include <cstdint>
#include <limits>
#include <optional>

// SporeNet
namespace SporeNet {
	// What is left of a player's DNA. Below 0 the cost gives some back. Nothing if they cannot pay.
	inline std::optional<uint32_t> Pay(uint32_t dna, int64_t cost) {
		constexpr int64_t most = std::numeric_limits<uint32_t>::max();
		if (cost > dna) {
			return std::nullopt;
		}
		return static_cast<uint32_t>(std::min(dna - std::max(cost, -most), most));
	}
}

#endif
