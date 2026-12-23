
// Include
#include "crystaltable.h"

#include <pugixml.hpp>

#include <iostream>
#include <utility>

// Game
namespace Game {
	CrystalTable::CrystalTable(std::vector<Entry> entries) : mEntries(std::move(entries)) {}

	const CrystalTable& CrystalTable::Instance() {
		static const CrystalTable table([] {
			constexpr auto path = "data/serverdata/crystaltuning/CrystalTuning.CrystalTuning.xml";
			std::vector<Entry> entries;
			pugi::xml_document document;
			if (!document.load_file(path)) {
				std::cout << "Cannot read " << path << std::endl;
				return entries;
			}
			for (const auto& node : document.child("crystaltuning").child("crystal").children("entry")) {
				entries.push_back({
					.noun = node.child("mpNoun").text().as_string(),
					.minLevel = node.child("minLevel").text().as_uint(),
					.maxLevel = node.child("maxLevel").text().as_uint(),
					.weight = node.child("weight").text().as_uint()
				});
			}
			return entries;
		}());
		return table;
	}

	const CrystalTable::Entry* CrystalTable::Pick(uint32_t level, const Roll& roll) const {
		const auto weightOf = [level](const Entry& entry) { return level >= entry.minLevel && level <= entry.maxLevel ? entry.weight : 0; };

		uint32_t total = 0;
		for (const auto& entry : mEntries) {
			total += weightOf(entry);
		}
		float left = roll() * static_cast<float>(total);
		for (const auto& entry : mEntries) {
			const auto weight = static_cast<float>(weightOf(entry));
			if (left < weight) {
				return &entry;
			}
			left -= weight;
		}
		return nullptr;
	}
}
