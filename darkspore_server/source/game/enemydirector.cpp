// Include
#include "enemydirector.h"
#include "directortuning.h"

#include <limits>

// Game
namespace Game {
	EnemyDirector::EnemyDirector(EnemyRoster roster, EnemyGroup::ChallengeOf challengeOf, uint32_t seed)
		: mRoster(std::move(roster)), mChallengeOf(std::move(challengeOf)), mRandom(seed) {}

	std::vector<uint32_t> EnemyDirector::Wanderers(Section section) {
		const auto chance = mIsFirstWanderer ? DirectorTuning::WandererFirstSpawnChance : DirectorTuning::WandererBaseSpawnChance;
		mIsFirstWanderer = Roll() < chance;
		if (!mIsFirstWanderer) {
			return {};
		}

		size_t count = 1;
		const auto& specials = mRoster.GetSpecials(section);
		const bool isSpecial = !specials.empty() && Roll() < DirectorTuning::SingleSpecialChance;
		if (!isSpecial && Roll() < DirectorTuning::WandererMultiSpawn) {
			const auto roll = Roll();
			count = roll < DirectorTuning::WandererMultiSpawnFour ? 4
				: roll < DirectorTuning::WandererMultiSpawnFour + DirectorTuning::WandererMultiSpawnThree ? 3 : 2;
		}

		const auto& kinds = isSpecial ? specials : mRoster.GetMinions(section);
		std::vector<uint32_t> nouns;
		for (; count > 0 && !kinds.empty(); --count) {
			nouns.push_back(kinds[std::uniform_int_distribution<size_t>(0, kinds.size() - 1)(mRandom)].noun);
		}
		return nouns;
	}

	std::vector<uint32_t> EnemyDirector::Spike(Section section, bool isDoingWell) {
		const auto outcome = NextOutcome(isDoingWell);
		mBefore = mLast;
		mLast = outcome;
		switch (outcome) {
			case Outcome::Hard: return FillSpike(section, DirectorTuning::SpikeGroupChallengeBase);
			case Outcome::Medium: return FillSpike(section, DirectorTuning::SpikeGroupChallengeBase / 2.f);
			default: return {};
		}
	}

	EnemyDirector::Outcome EnemyDirector::NextOutcome(bool isDoingWell) const {
		if (isDoingWell) {
			return mLast == Outcome::Hard && mBefore != Outcome::Hard ? Outcome::Medium : Outcome::Hard;
		}
		const bool wasEasy = (mBefore == Outcome::Medium && mLast == Outcome::Skip) || (mBefore == Outcome::Skip && mLast == Outcome::Medium);
		return mBefore == Outcome::Hard || wasEasy ? Outcome::Medium : Outcome::Skip;
	}

	std::vector<uint32_t> EnemyDirector::FillSpike(Section section, float budget) {
		auto sectionMinions = mRoster.GetMinions(section);
		auto nearMinions = mRoster.GetMinions(EnemyRoster::Next(section));
		nearMinions.insert(nearMinions.end(), sectionMinions.begin(), sectionMinions.end());
		auto allMinions = mRoster.GetMinions(Section::Any);
		auto sectionSpecials = mRoster.GetSpecials(section);
		auto allSpecials = mRoster.GetSpecials(Section::Any);

		size_t mostSpecials = 0;
		if (const auto roll = Roll(); roll < DirectorTuning::GroupSpecialMaxChance) {
			mostSpecials = std::numeric_limits<size_t>::max();
		} else if (roll < DirectorTuning::GroupSpecialMaxChance + DirectorTuning::GroupSpecialTwoChance) {
			mostSpecials = 2;
		} else if (roll < DirectorTuning::GroupSpecialMaxChance + DirectorTuning::GroupSpecialTwoChance + DirectorTuning::GroupSpecialOneChance) {
			mostSpecials = 1;
		}

		EnemyGroup group(budget, mChallengeOf, mRandom);
		size_t minions = 0;
		size_t specials = 0;
		while (!group.IsFull()) {
			auto& minionKinds = minions < DirectorTuning::GroupMinionSectionLimit ? sectionMinions
				: minions < DirectorTuning::GroupMinionNextSectionLimit ? nearMinions : allMinions;
			auto& specialKinds = specials < DirectorTuning::GroupSpecialSectionLimit ? sectionSpecials : allSpecials;

			const bool wantsSpecial = specials < mostSpecials && !specialKinds.empty();
			if (!wantsSpecial && minionKinds.empty()) {
				break;
			}
			if (group.TryAdd(wantsSpecial ? specialKinds : minionKinds)) {
				++(wantsSpecial ? specials : minions);
			}
		}
		return group.GetNouns();
	}

	float EnemyDirector::Roll() {
		return std::uniform_real_distribution<float>()(mRandom);
	}
}
