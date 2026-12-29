
#ifndef _GAME_DROPODDS_HEADER
#define _GAME_DROPODDS_HEADER

// Include
#include "noun.h"
#include "sporenet/partrarity.h"

#include <cstdint>
#include <functional>

// Game
namespace Game {
	// DropOdds
	// How much a defeated enemy or an opened chest gives, by the client's own routine (Darkspore.exe 0x9ce140)
	// and the numbers of EA's tuning files (docs/loot.md). worth is the source's challenge value.
	class DropOdds {
		public:
			// From 0 up to 1.
			using Roll = std::function<float()>;

			// An elite gives as much as something worth this much more.
			static constexpr int32_t eliteBonus = 30;

			// Crystals start on 1-4 (0x35820747 in ServerData's 0x3B01D7F6). The one on 1-3 is a gift of its script.
			static constexpr uint32_t crystalFirstDifficulty = 4;

			explicit DropOdds(Roll roll);

			// How many times to try for a crystal, and the chance of each try.
			uint32_t CrystalTries(NpcType type, uint32_t players) const;
			static float CrystalChance(int32_t worth, float crystalFind);

			// The same for an item.
			uint32_t ItemTries(NpcType type, uint32_t players) const;
			static float ItemChance(int32_t worth, uint32_t players, float lootFind);
			// scale makes the better ones that much more likely.
			SporeNet::PartRarity ItemRarity(uint32_t world, float scale = 1.f) const;

			// The DNA in one drop, 0 for none.
			uint32_t DNA(int32_t worth, uint32_t difficulty, float dnaFind) const;

		private:
			Roll mRoll;
	};
}

#endif
