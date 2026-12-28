
// Include
#include "campaign.h"

#include "utils/functions.h"

#include <pugixml.hpp>

#include <algorithm>
#include <iostream>

// Game
namespace Game {
	namespace {
		constexpr uint32_t levelsPerWorld = 4;
		constexpr uint32_t levelsPerRound = 24;

		// "zelems_4" is on zelems.
		std::string_view PlanetOf(std::string_view map) {
			return map.substr(0, map.find('_'));
		}
	}

	Campaign::Campaign(std::vector<CampaignLevel> levels) : mLevels(std::move(levels)) {
		mLevels.insert(mLevels.begin(), CampaignLevel { .name = "Darkspore_Tutorial_cryos_1" });
	}

	const Campaign& Campaign::Instance() {
		static const Campaign campaign(Read("data/serverdata/chainlevels/ChainLevels.ChainLevels.xml"));
		return campaign;
	}

	std::vector<CampaignLevel> Campaign::Read(const std::filesystem::path& path) {
		std::vector<CampaignLevel> levels;
		pugi::xml_document document;
		if (!document.load_file(path.c_str())) {
			std::cout << "Cannot read the campaign from " << path << std::endl;
			return levels;
		}
		// The installer's parser did not know the fields' names.
		for (const auto& entry : document.child("chainlevels").child("ChainLevel").children("entry")) {
			const auto hash = [&](const char* field) {
				const std::string name = entry.child(field).text().as_string();
				return name.empty() ? 0 : utils::hash_id(name);
			};
			const std::string file = entry.child("unk1").text().as_string();
			levels.push_back({
				.name = file.substr(0, file.find('.')),
				.film = hash("unk2"), .filmBetween = hash("unk3"), .filmAfter = hash("unk4"), .voice = hash("unk5")
			});
		}
		return levels;
	}

	const CampaignLevel* Campaign::Get(uint32_t index) const {
		return index < mLevels.size() ? &mLevels[index] : nullptr;
	}

	uint32_t Campaign::GetLast() const {
		return static_cast<uint32_t>(mLevels.size()) - 1;
	}

	std::string Campaign::DrawMap(uint32_t finished, std::string_view last, const std::function<size_t(size_t count)>& roll) const {
		std::vector<std::string> maps;
		for (uint32_t index = tutorial + 1; index <= std::min(finished, GetLast()); ++index) {
			if (std::ranges::find(maps, mLevels[index].name) == maps.end()) {
				maps.push_back(mLevels[index].name);
			}
		}
		if (maps.size() > 1) {
			std::erase(maps, last);
		}
		return maps.empty() ? std::string() : maps[roll(maps.size())];
	}

	bool Campaign::HasPlanetBoss(uint32_t index, std::string_view map) const {
		if (index == tutorial || index % levelsPerWorld != 0) {
			return false;
		}
		const uint32_t roundStart = (index - 1) / levelsPerRound * levelsPerRound;
		for (uint32_t story = roundStart + levelsPerWorld; story <= std::min(index, GetLast()); story += levelsPerWorld) {
			if (PlanetOf(mLevels[story].name) == PlanetOf(map)) {
				return true;
			}
		}
		return false;
	}

	uint32_t Campaign::FilmAfter(uint32_t index) const {
		if (const auto* finished = Get(index); finished && finished->filmAfter != 0) {
			return finished->filmAfter;
		}
		const auto* next = Get(index + 1);
		return next ? next->filmBetween : 0;
	}
}
