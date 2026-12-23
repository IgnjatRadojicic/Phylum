
#ifndef _GAME_CRYSTALGRID_HEADER
#define _GAME_CRYSTALGRID_HEADER

// Include
#include <array>
#include <cstddef>
#include <cstdint>

// Game
namespace Game {
	// CrystalGrid
	// The rules of the three by three grid that a player's crystals go in. Slots count from the top left,
	// row by row.
	class CrystalGrid {
		public:
			static constexpr size_t slots = 9;
			static constexpr size_t lineCount = 8;
			using Line = std::array<uint8_t, 3>;

			// Rows, columns, and the two diagonals (Darkspore.exe 0xa17b50).
			static constexpr std::array<Line, lineCount> lines {{
				{ 0, 1, 2 }, { 3, 4, 5 }, { 6, 7, 8 }, { 0, 3, 6 }, { 1, 4, 7 }, { 2, 5, 8 }, { 0, 4, 8 }, { 2, 4, 6 }
			}};
			static constexpr size_t firstDiagonal = 6;

			// Whether a player who has bought so many slots can use this one (0xa17a70). Three are free.
			static bool IsOpen(size_t slot, uint32_t bought);

			// In how many of the full lines each slot is.
			static std::array<uint8_t, slots> CountLines(const std::array<bool, lineCount>& full);
	};
}

#endif
