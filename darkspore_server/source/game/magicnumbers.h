
#ifndef _GAME_MAGICNUMBERS_HEADER
#define _GAME_MAGICNUMBERS_HEADER

// Include
#include <cstdint>

namespace pugi {
	class xml_node;
}

// Game
namespace Game {
	// MagicNumbers
	// The game's combat tuning sheet (MagicNumbers.MagicNumbers.xml). Only the values the server
	// uses are read. The defaults are the file's own values, for when it cannot be read.
	struct MagicNumbers {
		float dodgePercentCap = 0.8f; // nTuning.DodgePercentCap
		float resistPercentCap = 0.8f; // nTuning.ResistPercentCap
		float criticalDamageBonus = 2.f; // A critical hit's damage multiplier
		float primaryAttributeIgnoreAmount = 8.f; // Primary points that add nothing to healing

		// What one point of a primary stat adds (see StatShares)
		float healthPerStrength = 5.f;
		float physicalDefensePerDexterity = 6.f;
		float critRatingPerDexterity = 4.f;
		float energyDefensePerMind = 6.f;
		float manaPerMind = 1.f;

		// How much of LifeSteal and ManaSteal counts, by the kind of attack
		float leechForAoE = 0.5f;
		float leechForAbilities = 1.f;
		float leechForBasics = 1.f;

		// What an attack of this kind counts for stealing: an area attack only half.
		float LeechShare(bool isArea, bool isBasic) const;

		// Reads the <magicnumbers> root of the game's file.
		static MagicNumbers FromXml(const pugi::xml_node& root);

		// data/serverdata/magicnumbers, read on first use.
		static const MagicNumbers& Game();
	};
}

#endif
