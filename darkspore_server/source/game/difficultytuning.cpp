
// Include
#include "difficultytuning.h"
#include "databalance.h"

#include <pugixml.hpp>

#include <algorithm>
#include <cmath>
#include <iostream>

// Game
namespace Game {
	namespace {
		// Each value sits one level deeper: <entry><entry>10.0</entry></entry>
		std::vector<float> ReadTable(const pugi::xml_node& node) {
			std::vector<float> values;
			for (const auto& entry : node.children("entry")) {
				values.push_back(entry.child("entry").text().as_float());
			}
			return values;
		}

		float ValueAt(const std::vector<float>& table, uint32_t difficulty, float missing) {
			if (table.empty()) {
				return missing;
			}
			const size_t index = difficulty > 0 ? difficulty - 1 : 0;
			return table[std::min(index, table.size() - 1)];
		}
	}

	DifficultyTuning::DifficultyTuning(Tables tables) : mTables(std::move(tables)) {}

	DifficultyTuning::DifficultyTuning(Tables tables, Stars stars) : mTables(std::move(tables)), mStars(stars) {}

	DifficultyTuning DifficultyTuning::FromXml(const pugi::xml_node& root) {
		return DifficultyTuning({
			.ratingConversion = ReadTable(root.child("RatingConversion")),
			.health = ReadTable(root.child("HealthPercentIncrease")),
			.damage = ReadTable(root.child("DamagePercentIncrease"))
		}, {
			.healthFactor = root.child("StarModeHealthMult").text().as_float(1.f),
			.damageFactor = root.child("StarModeDamageMult").text().as_float(1.f),
			.eliteChance = root.child("StarModeEliteChanceAdd").text().as_float()
		});
	}

	const DifficultyTuning& DifficultyTuning::Game() {
		static const DifficultyTuning tuning = [] {
			constexpr const char* path = "data/serverdata/difficultytuning/DifficultyTuning.DifficultyTuning.xml";

			pugi::xml_document document;
			if (!document.load_file(path)) {
				std::cout << "Cannot read " << path << std::endl;
				return DifficultyTuning();
			}
			const auto root = document.child("difficultytuning");
			root.child("StarModeEliteChanceAdd").text().set(DataBalance::extraEliteChance);
			return FromXml(root);
		}();
		return tuning;
	}

	float DifficultyTuning::GetRatingConversion(uint32_t difficulty) const {
		return ValueAt(mTables.ratingConversion, difficulty, 0.f);
	}

	float DifficultyTuning::GetHealthMultiplier(uint32_t difficulty, uint32_t stars) const {
		return ValueAt(mTables.health, difficulty, 1.f) * std::pow(mStars.healthFactor, static_cast<float>(stars));
	}

	float DifficultyTuning::GetDamageMultiplier(uint32_t difficulty, uint32_t stars) const {
		return ValueAt(mTables.damage, difficulty, 1.f) * std::pow(mStars.damageFactor, static_cast<float>(stars));
	}

	float DifficultyTuning::GetExtraEliteChance(uint32_t stars) const {
		return mStars.eliteChance * static_cast<float>(stars);
	}
}
