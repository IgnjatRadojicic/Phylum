
#ifndef _UTILS_RATELIMIT_HEADER
#define _UTILS_RATELIMIT_HEADER

// Include
#include <algorithm>
#include <cstdint>

// utils
namespace utils {
	// RateLimit
	// So much at once, and then one more each time a while has passed.
	class RateLimit {
		public:
			struct Rule {
				uint32_t atOnce = 0; // 0: no limit
				uint64_t oneEveryMs = 0;
			};

			// Takes one if there is one left.
			bool TryTake(const Rule& rule, uint64_t now) {
				if (rule.atOnce == 0) {
					return true;
				}
				// Counted as the time at which all of them are there again. That needs no clock of its own.
				const uint64_t full = std::max(mFullAt, now);
				if (full - now > (rule.atOnce - 1) * rule.oneEveryMs) {
					return false;
				}
				mFullAt = full + rule.oneEveryMs;
				return true;
			}

			// Nothing would change if this one were forgotten.
			bool IsFull(uint64_t now) const { return mFullAt <= now; }

		private:
			uint64_t mFullAt = 0;
	};
}

#endif
