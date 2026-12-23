
// Include
#include "crystalgrid.h"

// Game
namespace Game {
	bool CrystalGrid::IsOpen(size_t slot, uint32_t bought) {
		// How many slots a player must have for each.
		constexpr std::array<uint32_t, slots> needed { 0, 0, 0, 4, 6, 7, 5, 8, 9 };
		return slot < slots && bought >= needed[slot];
	}

	std::array<uint8_t, CrystalGrid::slots> CrystalGrid::CountLines(const std::array<bool, lineCount>& full) {
		std::array<uint8_t, slots> counts {};
		for (size_t line = 0; line < lineCount; ++line) {
			for (const auto slot : lines[line]) {
				counts[slot] += full[line] ? 1 : 0;
			}
		}
		return counts;
	}
}
