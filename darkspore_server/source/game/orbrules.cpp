// Include
#include "orbrules.h"
#include "directortuning.h"

// Game
namespace Game {
	uint32_t CountOrbs(int32_t worth, const std::function<float()>& roll) {
		constexpr int32_t perOrb = 100;

		uint32_t count = 0;
		for (int32_t left = worth; left > 0; left -= perOrb) {
			if (roll() < static_cast<float>(left)) {
				++count;
			}
		}
		return count;
	}

	float HealthOrbChance(const std::vector<HeroReserves>& heroes) {
		HeroReserves average;
		if (!heroes.empty()) {
			average = { 0.f, 0.f };
			for (const auto& hero : heroes) {
				average.health += hero.health / static_cast<float>(heroes.size());
				average.mana += hero.mana / static_cast<float>(heroes.size());
			}
		}
		const float health = (1.f - average.health) * DirectorTuning::OrbNeedWeight + DirectorTuning::OrbBaseWeight;
		const float mana = (1.f - average.mana) * DirectorTuning::OrbNeedWeight + DirectorTuning::OrbBaseWeight;
		return health / (health + mana);
	}

	ResurrectOrbs::ResurrectOrbs()
		: ResurrectOrbs(Limits { DirectorTuning::ResurrectOrbLimit, DirectorTuning::ResurrectOrbDelayMs, DirectorTuning::ResurrectOrbKills }) {}

	void ResurrectOrbs::HeroDied(uint64_t now) {
		mDeathTime = now;
		mKillsAtDeath = mKills;
	}

	void ResurrectOrbs::EnemyDied() {
		++mKills;
	}

	bool ResurrectOrbs::Take(uint64_t now) {
		if (!mDeathTime || mGiven >= mLimits.most || now <= *mDeathTime + mLimits.delayMs
			|| mKills - mKillsAtDeath <= mLimits.kills) {
			return false;
		}
		mDeathTime.reset();
		++mGiven;
		return true;
	}
}
