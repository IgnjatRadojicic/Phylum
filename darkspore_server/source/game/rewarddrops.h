
#ifndef _GAME_REWARDDROPS_HEADER
#define _GAME_REWARDDROPS_HEADER

// Include
#include "dropodds.h"
#include "leveltrigger.h"

#include "sporenet/part.h"

#include <cstdint>
#include <memory>
#include <optional>
#include <unordered_map>
#include <vector>

// Game
namespace Game {
	class Catalyst;
	class DropThrower;
	class Instance;
	class Object;
	class Player;

	// RewardDrops
	// What a dead enemy or an opened chest gives the player besides orbs: crystals for the grid, DNA, which
	// is taken by touch, and items for the heroes (docs/loot.md).
	class RewardDrops {
		public:
			explicit RewardDrops(Instance& game);

			// types are DropType bits. The finder's luck counts; it may be null.
			void Drop(const Object& source, const Object* finder, uint32_t types);

			// For certain, whatever the source is worth.
			void DropOne(const Object& source, DropType type);

			// Lets heroes take the DNA they touch.
			void Update();

			// By the pick-up abilities. An item goes to everybody in the party. The object is gone afterwards, unless the player has no room.
			void TakeItem(Player& player, Object& item);
			void TakeCrystal(Player& player, Object& crystal);
			// False only for the first item on 1-1.
			bool SetFirstItemTaken();

			// Out of the player's grid, onto the ground.
			void PutDownCrystal(Player& player, uint32_t slot);

		private:
			struct LyingDNA {
				uint32_t object = 0;
				uint32_t amount = 0;
				uint64_t landsAt = 0;
				LevelTrigger trigger;
			};

			void DropRandomCrystal(DropThrower& thrower);
			void DropCrystal(DropThrower& thrower, const Catalyst& crystal);
			void DropDNA(DropThrower& thrower, uint32_t amount);
			void DropItem(DropThrower& thrower, bool isFromBoss);
			void GiveDNA(uint32_t amount);
			void GiveItem(const Player& player, const SporeNet::Part& part);
			void SaveFoundDNA(uint64_t now);

		private:
			Instance& mGame;
			DropOdds mOdds;
			std::vector<LyingDNA> mDNA;
			std::optional<uint64_t> mSaveDNAAt;
			std::unordered_map<uint32_t, SporeNet::Part> mItems; // By object
			uint64_t mLastItemId = 0;
			bool mIsFirstItemTaken = false;
	};
}

#endif
