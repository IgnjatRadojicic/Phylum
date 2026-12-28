
// Include
#include "herocost.h"

#include <algorithm>
#include <limits>

// SporeNet
namespace SporeNet {
	std::optional<HeroCost> PayForEdit(HeroCost now, int32_t cost, bool isChecked) {
		constexpr int64_t most = std::numeric_limits<uint32_t>::max();
		int64_t change = cost;
		if (change > now.dna) {
			return std::nullopt;
		}
		if (isChecked) {
			change = std::max(change, -static_cast<int64_t>(now.paid));
		}
		return HeroCost {
			.dna = static_cast<uint32_t>(std::min(now.dna - change, most)),
			.paid = static_cast<uint32_t>(std::clamp<int64_t>(now.paid + change, 0, most))
		};
	}
}
