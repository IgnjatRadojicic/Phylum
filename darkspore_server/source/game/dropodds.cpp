
// Include
#include "dropodds.h"
#include "itemlevel.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

// Game
namespace {
	// npcDropRarityChances of LootPreferences, in percent by world. The first is for no world.
	struct RarityChances {
		std::array<float, 19> uncommon;
		std::array<float, 19> rare;
		std::array<float, 19> epic;
	};

	constexpr RarityChances rarityChances {
		.uncommon = { 0, 20, 22, 24, 26, 28, 30, 32, 34, 36, 38, 40, 42, 44, 46, 48, 50, 52, 54 },
		.rare = { 0, 0, 4, 5, 6, 7, 8, 8.25f, 8.5f, 8.75f, 9, 9.25f, 9.5f, 9.75f, 10, 10.5f, 11, 11.5f, 12 },
		.epic = { 0, 0, 0, 0, 1, 1.2f, 1.4f, 1.6f, 1.8f, 2, 2.4f, 2.6f, 2.8f, 3, 3.2f, 3.4f, 3.6f, 3.8f, 4 }
	};

	// DNA grows by a percentage each step of the difficulty, and by less the higher it is.
	float DNAGrowth(uint32_t step) {
		constexpr uint32_t firstSteps = 70;
		constexpr uint32_t secondSteps = 60;
		const uint32_t first = std::min(step, firstSteps);
		const uint32_t second = std::min(step - first, secondSteps);
		const uint32_t third = step - first - second;
		return std::pow(1.03f, static_cast<float>(first)) * std::pow(1.02f, static_cast<float>(second)) * std::pow(1.01f, static_cast<float>(third));
	}
}

namespace Game {
	DropOdds::DropOdds(Roll roll) : mRoll(std::move(roll)) {}

	uint32_t DropOdds::CrystalTries(NpcType type, uint32_t players) const {
		return type == NpcType::Boss && mRoll() > 0.5f ? players * 2 : players;
	}

	float DropOdds::CrystalChance(int32_t worth, float crystalFind) {
		constexpr float percentPerWorth = 0.15f;
		// Whole percents, as the client rolls them.
		return std::floor(static_cast<float>(std::max(worth, 0)) * percentPerWorth * (1.f + crystalFind)) / 100.f;
	}

	uint32_t DropOdds::ItemTries(NpcType type, uint32_t players) const {
		switch (type) {
			case NpcType::Minion:
			case NpcType::Special:
			case NpcType::Agent:
				return 1;
			case NpcType::Boss: {
				const uint32_t mostMore = players * 2;
				return players * 3 + std::min(static_cast<uint32_t>(mRoll() * static_cast<float>(mostMore + 1)), mostMore);
			}
			case NpcType::Interactable:
			case NpcType::Captain:
				return players;
			default:
				return 0;
		}
	}

	float DropOdds::ItemChance(int32_t worth, uint32_t players, float lootFind) {
		constexpr float percentPerWorth = 0.45f;
		return static_cast<float>(players) * static_cast<float>(std::max(worth, 0)) * percentPerWorth * 0.01f * (1.f + lootFind);
	}

	SporeNet::PartRarity DropOdds::ItemRarity(uint32_t world, float scale) const {
		using SporeNet::PartRarity;
		const size_t row = std::min<size_t>(world, rarityChances.epic.size() - 1);
		// From 1 to 100, and the highest are the best.
		const float roll = std::ceil(mRoll() * 100.f);
		if (roll > 100.f - rarityChances.epic[row] * scale) {
			return PartRarity::Epic;
		}
		if (roll > 100.f - rarityChances.rare[row] * scale) {
			return PartRarity::Rare;
		}
		return roll > 100.f - rarityChances.uncommon[row] * scale ? PartRarity::Uncommon : PartRarity::Basic;
	}

	uint32_t DropOdds::DNA(int32_t worth, uint32_t difficulty, float dnaFind) const {
		constexpr float chance = 0.25f;
		constexpr float perWorth = 0.1f;
		if (worth <= 0 || difficulty == 0 || mRoll() > chance) {
			return 0;
		}
		// Rarer drops hold more, so the chance does not change what a level gives.
		const float spread = 0.5f + mRoll();
		const float amount = worth / chance * perWorth * DNAGrowth(ItemLevel::Step(difficulty)) * spread * (1.f + dnaFind);
		return std::max(static_cast<uint32_t>(std::lround(amount)), 1u);
	}
}
