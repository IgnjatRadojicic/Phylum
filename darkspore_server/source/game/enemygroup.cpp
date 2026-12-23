// Include
#include "enemygroup.h"
#include "directortuning.h"

// Game
namespace Game {
	EnemyGroup::EnemyGroup(float budget, ChallengeOf challengeOf, std::mt19937& random)
		: mChallengeOf(std::move(challengeOf)), mRandom(random), mBudget(budget) {}

	bool EnemyGroup::IsFull() const {
		return mNouns.size() >= DirectorTuning::GroupMostMembers || mCost >= mBudget;
	}

	bool EnemyGroup::TryAdd(std::vector<EnemyKind>& kinds) {
		if (kinds.empty()) {
			return false;
		}
		const auto index = std::uniform_int_distribution<size_t>(0, kinds.size() - 1)(mRandom);
		const auto noun = kinds[index].noun;
		const auto challenge = mChallenge + mChallengeOf(noun);
		const auto cost = (static_cast<float>(mNouns.size()) * DirectorTuning::GroupSizeScale + 1.f) * challenge;
		if (cost > mBudget) {
			std::erase_if(kinds, [noun](const EnemyKind& kind) { return kind.noun == noun; });
			return false;
		}
		mNouns.push_back(noun);
		mChallenge = challenge;
		mCost = cost;
		return true;
	}

	const std::vector<uint32_t>& EnemyGroup::GetNouns() const {
		return mNouns;
	}
}
