
// Include
#include "arenascore.h"

// Game
namespace Game {
	namespace {
		size_t IndexOf(ArenaScore::Team team) {
			return team == ArenaScore::Team::First ? 0 : 1;
		}
	}

	std::array<ArenaScore::Sum, 2> ArenaScore::SumUp(std::span<const Squad> squads) {
		std::array<Sum, 2> sums {};
		for (const auto& squad : squads) {
			auto& sum = sums[IndexOf(squad.team)];
			sum.living += squad.living;
			sum.health += squad.health;
			sum.mostHealth += squad.mostHealth;
		}
		return sums;
	}

	std::optional<ArenaScore::Team> ArenaScore::FindSurvivor(std::span<const Squad> squads, Team coin) {
		const auto [first, second] = SumUp(squads);
		if (first.living != 0 && second.living != 0) {
			return std::nullopt;
		}
		if (first.living == second.living) {
			return coin;
		}
		return first.living != 0 ? Team::First : Team::Second;
	}

	ArenaScore::Team ArenaScore::JudgeByTime(std::span<const Squad> squads, Team coin) {
		const auto [first, second] = SumUp(squads);
		if (first.living != second.living) {
			return first.living > second.living ? Team::First : Team::Second;
		}
		// The shares, multiplied out: a team without anybody has no health to divide by.
		const float firstShare = first.health * second.mostHealth;
		const float secondShare = second.health * first.mostHealth;
		if (firstShare != secondShare) {
			return firstShare > secondShare ? Team::First : Team::Second;
		}
		return coin;
	}

	void ArenaScore::EndRound(Team winner) {
		if (!GetWinner()) {
			mLastWinner = winner;
			++mWins[IndexOf(winner)];
		}
	}

	void ArenaScore::GiveUp(Team team) {
		const auto other = team == Team::First ? Team::Second : Team::First;
		if (!GetWinner()) {
			mLastWinner = other;
			mWins[IndexOf(other)] = roundsToWin;
		}
	}

	uint32_t ArenaScore::GetWins(Team team) const {
		return mWins[IndexOf(team)];
	}

	uint32_t ArenaScore::GetRound() const {
		return mWins[0] + mWins[1];
	}

	std::optional<ArenaScore::Team> ArenaScore::GetWinner() const {
		for (const auto team : { Team::First, Team::Second }) {
			if (GetWins(team) >= roundsToWin) {
				return team;
			}
		}
		return std::nullopt;
	}
}
