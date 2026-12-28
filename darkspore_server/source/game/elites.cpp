// Include
#include "elites.h"
#include "directortuning.h"

#include <pugixml.hpp>

#include <algorithm>
#include <iostream>
#include <iterator>

// Game
namespace Game {
	// EliteTuning
	EliteTuning::EliteTuning(std::vector<Level> levels) : mLevels(std::move(levels)) {}

	EliteTuning EliteTuning::FromXml(const pugi::xml_node& root) {
		std::vector<Level> levels;
		for (const auto& entry : root.child("perLevelTuning").children("entry")) {
			levels.push_back({
				.minion = {
					entry.child("chanceToSpawn").text().as_float(),
					entry.child("minAffixes").text().as_uint(),
					entry.child("maxAffixes").text().as_uint()
				},
				.special = {
					entry.child("specialChanceToSpawn").text().as_float(),
					entry.child("specialMinAffixes").text().as_uint(),
					entry.child("specialMaxAffixes").text().as_uint()
				}
			});
		}
		return EliteTuning(std::move(levels));
	}

	const EliteTuning& EliteTuning::Game() {
		static const EliteTuning tuning = [] {
			constexpr const char* path = "data/serverdata/elitenpcglobals/Tuning.EliteNPCGlobals.xml";

			pugi::xml_document document;
			if (!document.load_file(path)) {
				std::cout << "Cannot read " << path << std::endl;
				return EliteTuning();
			}
			return FromXml(document.child("elitenpcglobals"));
		}();
		return tuning;
	}

	EliteTuning::Chance EliteTuning::ForMinion(uint32_t difficulty) const {
		return difficulty < DirectorTuning::EliteMinionFirstDifficulty ? Chance {} : At(difficulty).minion;
	}

	EliteTuning::Chance EliteTuning::ForSpecial(uint32_t difficulty) const {
		return difficulty < DirectorTuning::EliteSpecialFirstDifficulty ? Chance {} : At(difficulty).special;
	}

	// The table starts at 0, which is the tutorial.
	EliteTuning::Level EliteTuning::At(uint32_t difficulty) const {
		return mLevels.empty() ? Level {} : mLevels[std::min<size_t>(difficulty, mLevels.size() - 1)];
	}

	// EliteDraw
	EliteDraw::EliteDraw(const EliteTuning& tuning, uint32_t difficulty, std::mt19937& random, float extraChance)
		: mMinion(tuning.ForMinion(difficulty)), mSpecial(tuning.ForSpecial(difficulty)),
		mIsSpecialReplaceable(difficulty >= DirectorTuning::EliteSpecialFirstDifficulty), mExtraChance(extraChance), mRandom(random) {}

	EliteDraw::Outcome EliteDraw::Draw(bool isSpecial) {
		if (isSpecial && mIsSpecialReplaceable && Roll() < DirectorTuning::EliteReplaceSpecialChance) {
			return Outcome::EliteMinionInstead;
		}
		return Roll() < (isSpecial ? mSpecial : mMinion).toSpawn + mExtraChance ? Outcome::Elite : Outcome::Common;
	}

	std::vector<uint32_t> EliteDraw::DrawAffixes(bool isSpecial, std::span<const uint32_t> affixes) {
		const auto& chance = isSpecial ? mSpecial : mMinion;
		const auto count = std::uniform_int_distribution(chance.minAffixes, std::max(chance.minAffixes, chance.maxAffixes))(mRandom);

		std::vector<uint32_t> drawn;
		std::ranges::sample(affixes, std::back_inserter(drawn), count, mRandom);
		return drawn;
	}

	float EliteDraw::Roll() {
		return std::uniform_real_distribution(0.f, 1.f)(mRandom);
	}
}
