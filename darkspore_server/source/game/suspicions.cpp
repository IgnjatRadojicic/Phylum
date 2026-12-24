
// Include
#include "suspicions.h"

#include <utility>

// Game
namespace Game {
	std::vector<Suspicion> Suspicions::Confirm(const std::vector<Suspicion>& seen) {
		std::vector<Suspicion> confirmed;
		std::map<Key, uint32_t> timesInARow;
		for (const auto& suspicion : seen) {
			const Key key { suspicion.rule, suspicion.object };
			const auto before = mTimesInARow.find(key);
			const auto times = (before == mTimesInARow.end() ? 0 : before->second) + 1;
			timesInARow.insert_or_assign(key, times);
			if (times == suspicion.looks) {
				confirmed.push_back(suspicion);
			}
		}
		mTimesInARow = std::move(timesInARow);
		return confirmed;
	}
}
