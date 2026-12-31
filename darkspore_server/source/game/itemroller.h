
#ifndef _GAME_ITEMROLLER_HEADER
#define _GAME_ITEMROLLER_HEADER

// Include
#include "itemstats.h"
#include "sporenet/partrarity.h"

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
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
		bool isBasic = false; // A suffix that a basic item can have
		std::vector<std::string> partTypes;    // Empty fits all. Some names are cut off in front ("nse").
		std::vector<std::string> scienceTypes;
		std::vector<std::string> classTypes;   // Of a body part
		std::string pictureKey;                // Of a body part, in the game's own packages
		AttributeValues values {}; // Of a prefix or suffix
		bool isNew = false;        // A suffix of ours, which a game without our file has no name for (AbilityItems)

		bool FitsLevel(uint32_t level) const;
		bool Improves(const ItemPiece& part) const;
	};

	// Where on a hero a part is worn.
	ItemSlot GetItemSlot(const ItemPiece& part);

	struct ItemTables {
		std::vector<ItemPiece> parts;
		std::vector<ItemPiece> prefixes;
		std::vector<ItemPiece> suffixes;

		static const ItemTables& Instance();

		// Null for a number that is not in the list.
		static const ItemPiece* Find(const std::vector<ItemPiece>& pieces, uint16_t id);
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

			// Without new items it is as in the game.
			ItemRoller(const ItemTables& tables, Random random, bool hasNewItems = false);

			// Nothing when the tables have no piece that fits, as in the client (Darkspore.exe 0x9cd990).
			// The difficulty decides which types of parts there are; the item's level, which of them.
			std::optional<RolledItem> Roll(uint32_t difficulty, uint32_t level, SporeNet::PartRarity rarity) const;
			// With this body part. Nothing if it does not come at the level, or in the rarity.
			std::optional<RolledItem> RollFor(uint16_t part, uint32_t level, SporeNet::PartRarity rarity) const;
			// A unique item with this name, on any part that goes with it. New or not does not matter.
			std::optional<RolledItem> RollNamed(uint16_t suffix, uint32_t level, SporeNet::PartRarity rarity) const;

			// Whether there are parts for this place yet: the first for hands and feet come later in the campaign.
			static bool Makes(ItemSlot slot, uint32_t difficulty);

		private:
			using Pick = std::function<bool(const ItemPiece&)>;
			std::optional<RolledItem> Improve(const ItemPiece& part, uint32_t level, SporeNet::PartRarity rarity, const ItemPiece* suffix = nullptr) const;
			std::string_view PickType(uint32_t difficulty) const;
			const ItemPiece* PickOne(const std::vector<ItemPiece>& pieces, const Pick& fits) const;

		private:
			const ItemTables& mTables;
			Random mRandom;
			bool mHasNewItems;
	};
}

#endif
