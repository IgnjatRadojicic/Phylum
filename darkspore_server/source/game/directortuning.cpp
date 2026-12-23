// Include
#include "directortuning.h"

#include <pugixml.hpp>

#include <algorithm>
#include <iostream>
#include <vector>

// Game
namespace {
	std::vector<uint32_t> ReadHordeWaves() {
		constexpr const char* path = "data/serverdata/directortuning/DirectorTuning.DirectorTuning.xml";

		std::vector<uint32_t> waves;
		pugi::xml_document document;
		if (!document.load_file(path)) {
			std::cout << "Cannot read " << path << std::endl;
			return waves;
		}
		// The installer's parser has the wrong name for it. The client's type calls the file's two
		// tables OrbDifficultyScale and HordeDifficultyWave (0xf72640).
		for (const auto& entry : document.child("directortuning").child("DamagePercentIncrease").children("entry")) {
			waves.push_back(entry.child("entry").text().as_uint());
		}
		return waves;
	}
}

namespace Game {
	uint32_t DirectorTuning::HordeWaveCount(uint32_t difficulty) {
		constexpr uint32_t atFirstLevel = 4;

		static const auto waves = ReadHordeWaves();
		if (waves.empty()) {
			return atFirstLevel;
		}
		const size_t index = difficulty > 0 ? difficulty - 1 : 0;
		return waves[std::min(index, waves.size() - 1)];
	}
}
