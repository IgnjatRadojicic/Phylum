
// Include
#include "botgear.h"
#include "itemlevel.h"
#include "ownedpart.h"

#include <algorithm>
#include <array>

// Game
namespace Game {
	namespace {
		constexpr std::array places { ItemSlot::Weapon, ItemSlot::Hand, ItemSlot::Foot, ItemSlot::Offense, ItemSlot::Defense, ItemSlot::Utility };
	}

	BotGear::BotGear(const ItemTables& tables, Random random) : mTables(tables), mRandom(std::move(random)) {}

	bool BotGear::CanWear(const Wearer& hero, const ItemPiece& piece) {
		const auto slot = GetItemSlot(piece);
		if ((slot == ItemSlot::Hand && !hero.hasHands) || (slot == ItemSlot::Foot && !hero.hasFeet)) {
			return false;
		}
		return piece.scienceTypes.empty() || std::ranges::find(piece.scienceTypes, hero.science) != piece.scienceTypes.end();
	}

	std::vector<SporeNet::Part> BotGear::Lend(const SporeNet::Parts& owned, const Wearer& hero, uint32_t difficulty) const {
		std::vector<SporeNet::Part> gear;
		const ItemRoller roller(mTables, mRandom);
		for (const auto place : places) {
			std::vector<const SporeNet::Part*> fitting;
			for (const auto& part : owned) {
				const auto* piece = ItemTables::Find(mTables.parts, part.GetRigblockId());
				const bool isTheirs = part.GetMarketStatus() == SporeNet::MarketStatus::Owned && !part.IsFlair();
				if (isTheirs && piece && GetItemSlot(*piece) == place && CanWear(hero, *piece)) {
					fitting.push_back(&part);
				}
			}
			if (!fitting.empty()) {
				gear.push_back(*fitting[mRandom(fitting.size())]);
				continue;
			}

			const bool isMissing = (place == ItemSlot::Hand && !hero.hasHands) || (place == ItemSlot::Foot && !hero.hasFeet);
			if (isMissing || !ItemRoller::Makes(place, difficulty)) {
				continue;
			}
			// The roller chooses the kind and the science itself: about one try in 30 fits.
			constexpr int tries = 300;
			const auto rarity = SporeNet::PartRarity::Rare;
			for (int i = 0; i < tries; ++i) {
				const auto rolled = roller.Roll(difficulty, ItemLevel::Of(difficulty, rarity, 1), rarity);
				const auto* piece = rolled ? ItemTables::Find(mTables.parts, rolled->part) : nullptr;
				if (piece && GetItemSlot(*piece) == place && CanWear(hero, *piece)) {
					gear.push_back(MakeOwnedPart(*rolled));
					break;
				}
			}
		}
		return gear;
	}
}
