
#ifndef _GAME_ITEMSTATS_HEADER
#define _GAME_ITEMSTATS_HEADER

// Include
#include "attributes.h"
#include "sporenet/partrarity.h"

#include <array>
#include <cstdint>

// Game
namespace Game {
	// A value for each attribute.
	using AttributeValues = std::array<float, static_cast<size_t>(AttributeType::Count)>;

	// ItemSlot
	enum class ItemSlot : uint8_t { Offense, Defense, Utility, Weapon, Hand, Foot };

	struct ItemPower;

	// MeasuredItem
	// What an item's stats come from. An improvement it does not have is null.
	struct MeasuredItem {
		ItemSlot slot = ItemSlot::Offense;
		uint32_t level = 1;
		SporeNet::PartRarity rarity = SporeNet::PartRarity::Basic;
		const AttributeValues* suffix = nullptr;
		const AttributeValues* prefix = nullptr;
		const AttributeValues* secondPrefix = nullptr;
		// The weapon of a hero without hands or feet also gives what those would.
		bool replacesHands = false;
		bool replacesFeet = false;
		const ItemPower* power = nullptr;
	};

	// ItemStats
	// What an item gives its hero, as the client works it out (Darkspore.exe 0x9cd3d0) with the numbers of
	// LootPreferences (docs/items.md).
	class ItemStats {
		public:
			// How much stronger things of a level are than those of level 0.
			static float LevelScale(uint32_t level);

			// Shares are fractions here (0.1), where the client shows percents (10).
			static AttributeValues Of(const MeasuredItem& item);

			// Whether the client shows it as percents.
			static bool IsShare(AttributeType attribute);

			// What a weapon multiplies its hero's damage by.
			static float WeaponScale(uint32_t level);

			// The level shown for a hero with these items' levels.
			static float GearScore(const std::array<uint32_t, 6>& levels);
	};
}

#endif
