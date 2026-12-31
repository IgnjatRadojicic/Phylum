
// Include
#include "hiddenweapons.h"

#include <iterator>
#include <utility>

// Game
namespace Game {
	void HiddenWeapons::Offer(std::vector<ItemPiece>& parts) {
		// In pairs, one for each hero: first the weapon that drops, then the hidden one. They change places.
		constexpr uint16_t firstPair = 10786;
		constexpr uint16_t lastPair = 10834;
		constexpr uint32_t neverDrops = 999;

		for (auto part = parts.begin(); part != parts.end(); ++part) {
			const auto hidden = std::next(part);
			if (hidden == parts.end()) {
				return;
			}
			const bool isPair = part->id >= firstPair && part->id <= lastPair && part->id % 2 == 0 && hidden->id == part->id + 1;
			if (isPair && hidden->minLevel == neverDrops) {
				std::swap(hidden->minLevel, part->minLevel);
			}
		}
	}
}
