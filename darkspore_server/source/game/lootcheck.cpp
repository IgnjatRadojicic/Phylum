
// Include
#include "lootcheck.h"

#include "itemlevel.h"
#include "itemroller.h"

#include <algorithm>
#include <format>
#include <fstream>
#include <map>
#include <random>

// Game
namespace Game {
	namespace {
		constexpr uint32_t lastDifficulty = 72;
		constexpr int rollsEach = 500;
		// The pairs of unique weapons, one for each hero: the first of each has made place for the second (HiddenWeapons)
		constexpr uint16_t firstWeapon = 10786;
		constexpr uint16_t lastWeapon = 10835;

		struct Found {
			size_t count = 0;
			uint32_t lowestLevel = ~0u;
			uint32_t lowestDifficulty = ~0u;
		};

		void Count(Found& found, const RolledItem& item, uint32_t difficulty) {
			++found.count;
			found.lowestLevel = std::min(found.lowestLevel, item.level);
			found.lowestDifficulty = std::min(found.lowestDifficulty, difficulty);
		}

		std::string Show(const Found& found) {
			return std::format("{} times, first at item level {} in {}-{}", found.count, found.lowestLevel, ItemLevel::World(found.lowestDifficulty), ItemLevel::Planet(found.lowestDifficulty));
		}
	}

	void LootCheck::Run(const std::filesystem::path& reportPath) {
		std::ofstream report(reportPath);
		const auto tell = [&](const std::string& name, bool isGood, const std::string& said) { report << "LOOT " << name << (isGood ? " good " : " wrong ") << said << "\n"; };
		const auto& tables = ItemTables::Instance();
		std::mt19937 dice(7); // The same each time
		const ItemRoller::Random random = [&](size_t count) { return std::uniform_int_distribution<size_t>(0, count - 1)(dice); };

		for (const bool hasNewItems : { true, false }) {
			const ItemRoller roller(tables, random, hasNewItems);
			std::map<uint16_t, Found> suffixes, weapons;
			size_t uniques = 0, tooEarly = 0;
			for (uint32_t difficulty = 1; difficulty <= lastDifficulty; ++difficulty) {
				for (const auto rarity : { SporeNet::PartRarity::Unique, SporeNet::PartRarity::RareUnique, SporeNet::PartRarity::EpicUnique }) {
					for (int i = 0; i < rollsEach; ++i) {
						const auto item = roller.Roll(difficulty, ItemLevel::Of(difficulty, rarity), rarity);
						if (!item) {
							continue;
						}
						if (const auto* const suffix = ItemTables::Find(tables.suffixes, item->suffix); suffix && suffix->isUnique) {
							++uniques;
							Count(suffixes[item->suffix], *item, difficulty);
							tooEarly += item->level < suffix->minLevel;
						}
						if (item->part >= firstWeapon && item->part <= lastWeapon) {
							Count(weapons[item->part], *item, difficulty);
						}
					}
				}
			}

			const std::string who = hasNewItems ? "with" : "without";
			size_t known = 0, seen = 0, ofNew = 0;
			for (const auto& suffix : tables.suffixes) {
				if (!suffix.isNew) {
					continue;
				}
				++known;
				if (const auto found = suffixes.find(suffix.id); found != suffixes.end()) {
					++seen;
					ofNew += found->second.count;
					report << "  " << who << " item " << suffix.id << " from level " << suffix.minLevel << ": " << Show(found->second) << "\n";
				}
			}
			tell("new-items-" + who, known == 30 && seen == (hasNewItems ? known : 0), std::format("{} of {} come, {} of {} unique items", seen, known, ofNew, uniques));
			tell("no-unique-before-its-level-" + who, tooEarly == 0, std::to_string(tooEarly));
			size_t second = 0, first = 0;
			for (const auto& [id, found] : weapons) {
				(id % 2 == 0 ? first : second) += 1;
				report << "  " << who << " weapon " << id << ": " << Show(found) << "\n";
			}
			tell("the-second-weapons-" + who, second == 25 && first == 0, std::format("{} of the second, {} of the first", second, first));
		}
	}
}
