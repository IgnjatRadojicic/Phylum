
#ifndef _GAME_FEATURELOCKS_HEADER
#define _GAME_FEATURELOCKS_HEADER

// Include
#include <cstdint>

// Game
namespace Game {
	// FeatureLocks
	// What a new player cannot use yet. The first five levels open it bit by bit, each just before its last
	// fight, by a script of the level (docs/progression.md). A level that has been won has opened its part.
	class FeatureLocks {
		public:
			// Places on the ability bar: 0 to 3 are the hero's own, 6 to 8 the squad's.
			static constexpr uint32_t allAbilities = 9;

			static FeatureLocks After(uint32_t levelsWon);
			// The tutorial begins with one hero and its basic attack.
			static FeatureLocks InTutorial();
			static bool IsOverdriveLockedAfter(uint32_t levelsWon);

			// Darkspore.exe 0xa05120
			void UnlockNextAbility();
			void UnlockCrystals();
			void UnlockSecondHero();

			// Darkspore.exe 0x9c2a60. With five, a hero has only its own of the squad's.
			bool IsAbilityOpen(uint32_t place, uint32_t heroInSquad) const;

			uint32_t GetOpenAbilities() const { return mOpenAbilities; }
			bool AreCrystalsLocked() const { return mAreCrystalsLocked; }
			// How many of the squad may come onto the field.
			uint32_t GetOpenHeroes() const { return mOpenHeroes; }

		private:
			static constexpr uint32_t allHeroes = 0xFF;

			uint32_t mOpenAbilities = allAbilities;
			uint32_t mOpenHeroes = allHeroes;
			bool mAreCrystalsLocked = false;
	};
}

#endif
