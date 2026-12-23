// Include
#include "enemyroster.h"

#include <algorithm>
#include <numeric>

// Game
namespace {
	using Game::EnemyKind;
	using Kinds = std::vector<EnemyKind>;

	constexpr uint32_t secondDifficulty = 25;
	constexpr uint32_t thirdDifficulty = 49;
	constexpr float planetSpecialsChance = 0.75f; // 0xfd289c is the other share

	size_t Pick(size_t count, std::mt19937& random) {
		return std::uniform_int_distribution<size_t>(0, count - 1)(random);
	}

	void Take(size_t count, const Kinds& pool, Kinds& result, std::mt19937& random) {
		std::ranges::sample(pool, std::back_inserter(result), static_cast<std::ptrdiff_t>(count), random);
	}

	// Gives every kind once before it gives one again.
	class Bag {
		public:
			explicit Bag(const Kinds& kinds) : mKinds(kinds) {}

			void Draw(size_t count, Kinds& result, std::mt19937& random) {
				if (mKinds.empty()) {
					return;
				}
				for (; count > 0; --count) {
					if (mLeft.empty()) {
						mLeft.resize(mKinds.size());
						std::iota(mLeft.begin(), mLeft.end(), size_t { 0 });
					}
					const auto at = mLeft.begin() + static_cast<std::ptrdiff_t>(Pick(mLeft.size(), random));
					result.push_back(mKinds[*at]);
					mLeft.erase(at);
				}
			}

		private:
			const Kinds& mKinds;
			std::vector<size_t> mLeft;
	};
}

namespace Game {
	EnemyRoster EnemyRoster::Draw(const Pools& pools, uint32_t difficulty, std::mt19937& random) {
		const bool isThird = difficulty >= thirdDifficulty;
		const bool isFirst = difficulty < secondDifficulty;

		EnemyRoster::Kinds chosen;
		Take(1, pools.level.minions, chosen.minions, random);
		Take(isThird ? 0 : 1, pools.planet.minions, chosen.minions, random);
		Take(1, pools.primary.minions, chosen.minions, random);
		Take(isThird ? 1 : 0, pools.secondary.minions, chosen.minions, random);

		size_t planetSpecials = 1;
		size_t primarySpecials = 1;
		if (isFirst) {
			const bool fromPlanet = std::uniform_real_distribution<float>()(random) < planetSpecialsChance;
			++(fromPlanet ? planetSpecials : primarySpecials);
		}
		Take(planetSpecials, pools.planet.specials, chosen.specials, random);
		Take(primarySpecials, pools.primary.specials, chosen.specials, random);
		Take(isFirst ? 0 : 1, pools.secondary.specials, chosen.specials, random);

		return Split(std::move(chosen.minions), std::move(chosen.specials), random);
	}

	EnemyRoster EnemyRoster::Split(std::vector<EnemyKind> minions, std::vector<EnemyKind> specials, std::mt19937& random) {
		// SectionConfig has the same four choices for every difficulty, and a level never uses one twice.
		constexpr size_t minionsPerSection = 2;
		std::vector<size_t> specialCounts { 1, 2, 1, 2 };

		EnemyRoster roster;
		auto& all = roster.mSections[static_cast<size_t>(Section::Any)];
		all.minions = std::move(minions);
		all.specials = std::move(specials);

		Bag minionBag(all.minions);
		Bag specialBag(all.specials);
		for (const auto section : { Section::A, Section::B, Section::C }) {
			auto& kinds = roster.mSections[static_cast<size_t>(section)];
			const auto count = specialCounts.begin() + static_cast<std::ptrdiff_t>(Pick(specialCounts.size(), random));
			minionBag.Draw(minionsPerSection, kinds.minions, random);
			specialBag.Draw(*count, kinds.specials, random);
			specialCounts.erase(count);
		}
		return roster;
	}

	const std::vector<EnemyKind>& EnemyRoster::GetMinions(Section section) const {
		return At(section).minions;
	}

	const std::vector<EnemyKind>& EnemyRoster::GetSpecials(Section section) const {
		return At(section).specials;
	}

	EnemyRoster::Section EnemyRoster::Next(Section section) {
		switch (section) {
			case Section::A: return Section::B;
			case Section::B: return Section::C;
			case Section::C: return Section::A;
			default: return section;
		}
	}

	const EnemyRoster::Kinds& EnemyRoster::At(Section section) const {
		return mSections[static_cast<size_t>(section)];
	}
}
