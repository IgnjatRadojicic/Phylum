#ifndef _GAME_ENEMYGROUP_HEADER
#define _GAME_ENEMYGROUP_HEADER

// Include
#include "enemyroster.h"

#include <functional>
#include <random>
#include <vector>

// Game
namespace Game {
	// EnemyGroup
	// Fills a group with random kinds until its budget is spent. Every enemy costs its challenge value, and
	// each member already there makes the whole group dearer (Darkspore.exe 0x9fba70).
	class EnemyGroup {
		public:
			using ChallengeOf = std::function<float(uint32_t noun)>;

			EnemyGroup(float budget, ChallengeOf challengeOf, std::mt19937& random);

			bool IsFull() const;

			// Adds one of the kinds, or takes the one it drew off the list when that is too dear.
			bool TryAdd(std::vector<EnemyKind>& kinds);

			const std::vector<uint32_t>& GetNouns() const;

		private:
			std::vector<uint32_t> mNouns;
			ChallengeOf mChallengeOf;
			std::mt19937& mRandom;
			float mBudget;
			float mChallenge = 0.f; // Of the members, without the scale
			float mCost = 0.f;
	};
}

#endif
