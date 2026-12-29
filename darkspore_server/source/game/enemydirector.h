#ifndef _GAME_ENEMYDIRECTOR_HEADER
#define _GAME_ENEMYDIRECTOR_HEADER

// Include
#include "enemygroup.h"
#include "enemyroster.h"

// Game
namespace Game {
	// EnemyDirector
	// Decides what a spawn point gives when a hero comes near it. How a group is filled is the client's
	// (0x9fd660, 0x9fdd50); when one comes at all was only on EA's servers (docs/director.md).
	class EnemyDirector {
		public:
			using Section = EnemyRoster::Section;

			// What the host has made of it: factors (GameRules).
			struct Strength {
				float groupSize = 1.f;
				float wanderers = 1.f;
			};

			EnemyDirector() = default;
			EnemyDirector(EnemyRoster roster, EnemyGroup::ChallengeOf challengeOf, uint32_t seed) : EnemyDirector(std::move(roster), std::move(challengeOf), seed, Strength()) {}
			EnemyDirector(EnemyRoster roster, EnemyGroup::ChallengeOf challengeOf, uint32_t seed, Strength strength);

			// A few minions, now and then.
			std::vector<uint32_t> Wanderers(Section section);
			// A fight: big, half as big, or none, never the same twice without reason.
			std::vector<uint32_t> Spike(Section section, bool isDoingWell);
			// One wave of a horde.
			std::vector<uint32_t> HordeWave(Section section, float budget, uint32_t difficulty);

		private:
			enum class Outcome { Hard, Medium, Skip };

			Outcome NextOutcome(bool isDoingWell) const;
			std::vector<uint32_t> FillSpike(Section section, float budget);
			size_t RollMostSpecials(float anyChance, float twoChance, float oneChance, size_t any);

			float Roll();

		private:
			EnemyRoster mRoster;
			EnemyGroup::ChallengeOf mChallengeOf;
			Strength mStrength;
			std::mt19937 mRandom;

			bool mIsFirstWanderer = true;
			Outcome mBefore = Outcome::Medium;
			Outcome mLast = Outcome::Skip;
	};
}

#endif
