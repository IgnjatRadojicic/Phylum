
// Include
#include "pursuitreminder.h"

// RakNet
namespace RakNet {
	// PursuitReminder
	void PursuitReminder::Start(const Answer& answer, uint64_t nowMs) {
		mRepeat = Repeat { answer, nowMs + repeatMs, nowMs + durationMs };
	}

	void PursuitReminder::Stop() {
		mRepeat.reset();
	}

	std::optional<PursuitReminder::Answer> PursuitReminder::TakeDue(uint64_t nowMs) {
		if (!mRepeat || nowMs < mRepeat->nextMs) {
			return std::nullopt;
		}

		const auto answer = mRepeat->answer;
		mRepeat->nextMs = nowMs + repeatMs;
		if (mRepeat->nextMs > mRepeat->untilMs) {
			mRepeat.reset();
		}
		return answer;
	}
}
