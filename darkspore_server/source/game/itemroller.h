
#ifndef _GAME_ITEMROLLER_HEADER
#define _GAME_ITEMROLLER_HEADER

// Include
#include "sporenet/partrarity.h"

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

// Game
namespace Game {
	// ItemPiece
	// A body part, or a prefix or suffix that improves one, as the game's loot tables list them.
	struct ItemPiece {
		uint16_t id = 0;
		uint32_t minLevel = 0;
		uint32_t maxLevel = 0;
		bool isUnique = false;
		std::vector<std::string> partTypes;    // Empty fits all. Some names are cut off in front ("nse").
		std::vector<std::string> classTypes;
		std::vector<std::string> scienceTypes;

		bool FitsLevel(uint32_t level) const;
		bool Improves(const ItemPiece& part) const;
	};

	struct ItemTables {
		std::vector<ItemPiece> parts;
		std::vector<ItemPiece> prefixes;
		std::vector<ItemPiece> suffixes;

		static const ItemTables& Instance();
	};

	// RolledItem
	// The pieces' numbers, 0 for none.
	struct RolledItem {
		uint16_t part = 0;
		uint16_t prefix = 0;
		uint16_t secondPrefix = 0;
		uint16_t suffix = 0;
		uint32_t level = 0;
		uint32_t price = 0;
		SporeNet::PartRarity rarity = SporeNet::PartRarity::Basic;
	};

	// ItemRoller
	// Puts an item together: a part of the level, and as many improvements as its rarity has
	// (docs/missionend.md).
	class ItemRoller {
		public:
			// A number below the given one.
			using Random = std::function<size_t(size_t)>;

			ItemRoller(const ItemTables& tables, Random random);

			std::optional<RolledItem> Roll(uint32_t level, SporeNet::PartRarity rarity) const;

			static uint32_t PriceOf(uint32_t level);

		private:
			using Pick = std::function<bool(const ItemPiece&)>;
			const ItemPiece* PickOne(const std::vector<ItemPiece>& pieces, const Pick& fits) const;

		private:
			const ItemTables& mTables;
			Random mRandom;
	};
}

#endif
