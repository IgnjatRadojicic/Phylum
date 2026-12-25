
// Include
#include "arenaround.h"

// Game
namespace Game {
	void ArenaRound::Begin(uint64_t now) {
		mPhase = Phase::Countdown;
		mEnd = now + countdown;
	}

	std::optional<ArenaRound::Event> ArenaRound::Update(uint64_t now, std::span<const ArenaScore::Squad> squads, ArenaScore::Team coin, ArenaScore& score) {
		const bool isTimeUp = now >= mEnd;
		switch (mPhase) {
			case Phase::None:
				return std::nullopt;

			case Phase::Countdown:
				if (!isTimeUp) {
					return std::nullopt;
				}
				mPhase = Phase::Fight;
				mEnd = now + ArenaScore::roundLength;
				return Event::Fight;

			case Phase::Fight: {
				auto winner = ArenaScore::FindSurvivor(squads, coin);
				if (!winner && isTimeUp) {
					winner = ArenaScore::JudgeByTime(squads, coin);
				}
				if (!winner) {
					return std::nullopt;
				}
				score.EndRound(*winner);
				mTimeFought += now - (mEnd - ArenaScore::roundLength);
				mPhase = Phase::Rest;
				mEnd = now + (score.GetWinner() ? restAfterMatch : restAfterRound);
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
