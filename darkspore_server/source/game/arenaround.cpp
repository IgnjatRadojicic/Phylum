
// Include
#include "arenaround.h"

#include <algorithm>

// Game
namespace Game {
	void ArenaRound::Begin(uint64_t now, const ArenaScore& score) {
		mPhase = score.GetWinner() ? Phase::Rest : Phase::Countdown;
		mEnd = score.GetWinner() ? now : now + mCountdown;
		mClock = 0;
	}

	void ArenaRound::EndFightIn(uint64_t now, uint64_t milliseconds) {
		if (mPhase == Phase::Fight) {
			mEnd = now + std::min(milliseconds, ArenaScore::roundLength);
		}
	}

	uint64_t ArenaRound::GetClock(uint64_t now) const {
		return mPhase == Phase::Fight ? now + ArenaScore::roundLength - mEnd : mClock;
	}

	std::optional<ArenaRound::Event> ArenaRound::Update(uint64_t now, std::span<const ArenaScore::Squad> squads, ArenaScore::Team coin, ArenaScore& score) {
		const bool isTimeUp = now >= mEnd;
		switch (mPhase) {
			case Phase::None:
				return std::nullopt;

			case Phase::Countdown:
				if (score.GetWinner()) {
					mPhase = Phase::Rest;
					mEnd = now + restAfterMatch;
					return Event::Over;
				}
				if (!isTimeUp) {
					return std::nullopt;
				}
				mPhase = Phase::Fight;
				mEnd = now + ArenaScore::roundLength;
				return Event::Fight;

			case Phase::Fight: {
				auto winner = score.GetWinner(); // Given up
				if (!winner) {
					winner = ArenaScore::FindSurvivor(squads, coin);
				}
				if (!winner && isTimeUp) {
					winner = ArenaScore::JudgeByTime(squads, coin);
				}
				if (!winner) {
					return std::nullopt;
				}
				score.EndRound(*winner);
				mClock = GetClock(now);
				mTimeFought += mClock;
				mPhase = Phase::Rest;
				mEnd = now + (score.GetWinner() ? restAfterMatch : mRestAfterRound);
				return Event::Over;
			}

			case Phase::Rest:
				if (!isTimeUp) {
					return std::nullopt;
				}
				mPhase = Phase::None;
				return score.GetWinner() ? Event::ShowResults : Event::NextRound;
		}
		return std::nullopt;
	}
}
