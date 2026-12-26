
// Include
#include "equippeditems.h"
#include "itempowers.h"
#include "itemroller.h"
#include "noun.h"

#include <algorithm>
#include <string_view>
#include <utility>

// Game
namespace {
	using Game::ItemPiece;
	using Game::ItemTables;

	const Game::AttributeValues* ValuesOf(const std::vector<ItemPiece>& pieces, uint16_t id) {
		const auto* piece = ItemTables::Find(pieces, id);
		return piece ? &piece->values : nullptr;
	}
}

namespace Game {
	std::optional<MeasuredItem> Measure(const SporeNet::Part& part, const PlayerClass& hero) {
		const auto& tables = ItemTables::Instance();
		const auto* piece = ItemTables::Find(tables.parts, part.GetRigblockId());
		if (!piece) {
			return std::nullopt;
		}
		return MeasuredItem {
			.slot = GetItemSlot(*piece),
			.level = part.GetLevel(),
			.rarity = part.GetRarity(),
			.suffix = ValuesOf(tables.suffixes, part.GetSuffixId()),
			.prefix = ValuesOf(tables.prefixes, part.GetPrefixId()),
			.secondPrefix = ValuesOf(tables.prefixes, part.GetPrefixSecondaryId()),
			.replacesHands = !hero.HasHands(),
			.replacesFeet = !hero.HasFeet(),
			.power = FindItemPower(part.GetSuffixId())
		};
	}

	HeroGear GetHeroGear(const SporeNet::Parts& parts, uint32_t creatureId, const PlayerClass& hero) {
		std::vector<MeasuredItem> items;
		for (const auto& part : parts) {
			if (part.GetEquippedToCreatureId() != creatureId || part.IsFlair()) {
				continue;
			}
			if (const auto item = Measure(part, hero)) {
				items.push_back(*item);
			}
		}
		return HeroGear(items);
	}
}
