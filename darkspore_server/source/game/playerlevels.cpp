
// Include
#include "playerlevels.h"

#include <algorithm>
#include <array>

// Game
namespace Game {
	namespace {
		// The most experience of each level, from 1 (0xC0B32F0F in ServerData's 0x3B01D7F6).
		constexpr std::array<uint32_t, PlayerLevels::highest - 1> mostOfLevel {
			100, 200, 3000, 6000, 9000, 12000, 15000, 18000, 21000, 24500,
			28500, 33000, 38000, 43000, 48000, 53000, 58000, 63000, 68000, 73000,
			78000, 83000, 88000, 93500, 99500, 106000, 113000, 120500, 128500, 137000,
			146000, 155500, 165500, 176000, 187000, 198500, 210500, 223000, 236000, 249500,
			263500, 278000, 293000, 308500, 324500, 341000, 358000, 375500, 393500, 412000,
			431000, 451000, 471500, 492500, 514000, 536000, 558500, 581500, 605000, 629000,
			653500, 678500, 704500, 731500, 759500, 788500, 818500, 849500, 881500, 914500,
			948500, 983500, 1019500, 1056500, 1094500, 1133500, 1173500, 1214500, 1256500, 1299500,
			1343500, 1388500, 1434500, 1481500, 1529500, 1578500, 1628500, 1679500, 1731500, 1784500,
			1839500, 1896500, 1955500, 2016500, 2080500, 2149500, 2225500, 2310500, 2410500
		};
	}

	uint32_t PlayerLevels::Of(uint32_t experience) {
		if (experience >= MostExperience()) {
			return highest;
		}
		const auto level = std::ranges::lower_bound(mostOfLevel, experience);
		return static_cast<uint32_t>(level - mostOfLevel.begin()) + 1;
	}

	uint32_t PlayerLevels::HeroesFor(uint32_t level) {
		constexpr uint32_t afterTutorial = 3;
		return level > afterTutorial ? level - afterTutorial : 0;
	}

	uint32_t PlayerLevels::MostExperience() {
		return mostOfLevel.back();
	}
}
