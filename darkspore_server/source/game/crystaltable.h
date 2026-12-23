
#ifndef _GAME_CRYSTALTABLE_HEADER
#define _GAME_CRYSTALTABLE_HEADER

// Include
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

// Game
namespace Game {
	// CrystalTable
	// Which crystals (the players' texts call them catalysts) an enemy can drop: the game's CrystalTuning.
	class CrystalTable {
		public:
			struct Entry {
				std::string noun;
				uint32_t minLevel = 0;
				uint32_t maxLevel = 0;
				uint32_t weight = 0;
			};

			// From 0 up to 1.
			using Roll = std::function<float()>;

			explicit CrystalTable(std::vector<Entry> entries);
			static const CrystalTable& Instance();

			// By weight, from those of the level. Null when there are none (Darkspore.exe 0xa18390).
			const Entry* Pick(uint32_t level, const Roll& roll) const;

		private:
			std::vector<Entry> mEntries;
	};
}

#endif
