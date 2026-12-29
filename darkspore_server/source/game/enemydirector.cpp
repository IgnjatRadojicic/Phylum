// Include
#include "enemydirector.h"
#include "directortuning.h"

#include <algorithm>
#include <array>
#include <limits>

// Game
namespace {
	using namespace Game;

	using Kinds = std::vector<EnemyKind>;

	Kinds Join(Kinds first, const Kinds& second) {
		first.insert(first.end(), second.begin(), second.end());
		return first;
	}

	Kinds HordeLegal(Kinds kinds) {
		std::erase_if(kinds, [](const EnemyKind& kind) { return !kind.isHordeLegal; });
		return kinds;
	}

	// The kinds a group's next minion or special may be, which widens as it gets more of them.
	struct Choice {
		Kinds ofSection;
		Kinds ofTwoSections;
		Kinds ofAll;
		size_t sectionLimit = 0;
		size_t twoSectionsLimit = 0;
		Kinds otherwise {}; // When the ones above run out
		size_t count = 0;

		Kinds& Now() {
			auto& kinds = count < sectionLimit ? ofSection : count < twoSectionsLimit ? ofTwoSections : ofAll;
			return kinds.empty() ? otherwise : kinds;
		}
	};

	// Specials first, up to their limit, and then minions, until the budget is spent.
	std::vector<uint32_t> Fill(EnemyGroup group, Choice minions, Choice specials, size_t mostSpecials) {
		while (!group.IsFull()) {
			const bool wantsSpecial = specials.count < mostSpecials && !specials.Now().empty();
			auto& choice = wantsSpecial ? specials : minions;
			if (choice.Now().empty()) {
				break;
			}
			if (group.TryAdd(choice.Now())) {
				++choice.count;
			}
		}
		return group.GetNouns();
	}
}

namespace Game {
	EnemyDirector::EnemyDirector(EnemyRoster roster, EnemyGroup::ChallengeOf challengeOf, uint32_t seed, Strength strength)
		: mRoster(std::move(roster)), mChallengeOf(std::move(challengeOf)), mStrength(strength), mRandom(seed) {}

	std::vector<uint32_t> EnemyDirector::Wanderers(Section section) {
		const auto chance = mIsFirstWanderer ? DirectorTuning::WandererFirstSpawnChance : DirectorTuning::WandererBaseSpawnChance;
		mIsFirstWanderer = Roll() < chance * mStrength.wanderers;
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
			case Outcome::Hard: return FillSpike(section, DirectorTuning::SpikeGroupChallengeBase * mStrength.groupSize);
			case Outcome::Medium: return FillSpike(section, DirectorTuning::SpikeGroupChallengeBase / 2.f * mStrength.groupSize);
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
		Choice minions {
			mRoster.GetMinions(section),
			Join(mRoster.GetMinions(EnemyRoster::Next(section)), mRoster.GetMinions(section)),
			mRoster.GetMinions(Section::Any),
			DirectorTuning::GroupMinionSectionLimit, DirectorTuning::GroupMinionNextSectionLimit
		};
		Choice specials {
			mRoster.GetSpecials(section), {}, mRoster.GetSpecials(Section::Any),
			DirectorTuning::GroupSpecialSectionLimit, DirectorTuning::GroupSpecialSectionLimit
		};
		const auto mostSpecials = RollMostSpecials(DirectorTuning::GroupSpecialMaxChance, DirectorTuning::GroupSpecialTwoChance,
			DirectorTuning::GroupSpecialOneChance, std::numeric_limits<size_t>::max());
		return Fill(EnemyGroup(budget, mChallengeOf, mRandom), std::move(minions), std::move(specials), mostSpecials);
	}

	std::vector<uint32_t> EnemyDirector::HordeWave(Section section, float budget, uint32_t difficulty) {
		// The section after this one or the one before it, and specials from any one section.
		const auto next = EnemyRoster::Next(section);
		const auto beside = Roll() < 0.5f ? EnemyRoster::Next(next) : next;
		const std::array sections { Section::A, Section::B, Section::C };
		const auto specialSection = sections[std::uniform_int_distribution<size_t>(0, sections.size() - 1)(mRandom)];

		Choice minions {
			HordeLegal(mRoster.GetMinions(section)),
			HordeLegal(Join(mRoster.GetMinions(beside), mRoster.GetMinions(section))),
			HordeLegal(mRoster.GetMinions(Section::Any)),
			DirectorTuning::HordeMinionSectionLimit, DirectorTuning::HordeMinionNextSectionLimit
		};
		// A section may have none for a horde: then any of the level's, and if need be those not meant for one (0x9fdcc0).
		minions.otherwise = minions.ofAll.empty() ? mRoster.GetMinions(Section::Any) : minions.ofAll;
		Choice specials {
			HordeLegal(mRoster.GetSpecials(specialSection)), {}, HordeLegal(mRoster.GetSpecials(Section::Any)),
			DirectorTuning::HordeSpecialSectionLimit, DirectorTuning::HordeSpecialSectionLimit
		};
		const size_t any = difficulty < DirectorTuning::HordeSpecialMaxTwo ? 2
			: difficulty < DirectorTuning::HordeSpecialMaxThree ? 3
			: difficulty < DirectorTuning::HordeSpecialMaxFour ? 4 : std::numeric_limits<size_t>::max();
		const auto mostSpecials = RollMostSpecials(DirectorTuning::HordeSpecialMaxChance, DirectorTuning::HordeSpecialTwoChance,
			DirectorTuning::HordeSpecialOneChance, any);
		return Fill(EnemyGroup(budget, mChallengeOf, mRandom), std::move(minions), std::move(specials), mostSpecials);
	}

	size_t EnemyDirector::RollMostSpecials(float anyChance, float twoChance, float oneChance, size_t any) {
		const auto roll = Roll();
		return roll < anyChance ? any
			: roll < anyChance + twoChance ? 2
			: roll < anyChance + twoChance + oneChance ? 1 : 0;
	}

	float EnemyDirector::Roll() {
		return std::uniform_real_distribution<float>()(mRandom);
	}
}
