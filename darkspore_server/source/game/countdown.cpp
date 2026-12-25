
// Include
#include "countdown.h"

#include <array>

// Game
namespace Game {
	namespace {
		// Seconds before the end, each a warning.
		constexpr std::array<uint32_t, 2> warnings { 60, 20 };
	}

	void Countdown::Start(uint64_t now) {
		if (!mEnd) {
			mEnd = now + length;
			mWarnings = 0;
		}
	}

	void Countdown::Stop() {
		mEnd.reset();
	}

	bool Countdown::IsOver(uint64_t now) const {
		return mEnd && now >= *mEnd;
	}

	std::optional<uint32_t> Countdown::TakeWarning(uint64_t now) {
		if (!mEnd || mWarnings >= warnings.size() || now + warnings[mWarnings] * 1000ull < *mEnd) {
			return std::nullopt;
		}
		return warnings[mWarnings++];
	}
}
