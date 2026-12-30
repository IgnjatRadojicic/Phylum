
#ifndef _GAME_HERONUMBERS_HEADER
#define _GAME_HERONUMBERS_HEADER

// Include
#include "abilityscripts.h"

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

// Game
namespace Game {
	// HeroBase
	// What a hero's class gives.
	struct HeroBase {
		float strength = 0;
		float dexterity = 0;
		float mind = 0;
		float health = 0;
		float mana = 0;
		float physicalDefense = 0;
		float energyDefense = 0;
		float critical = 0;
		float weaponMin = 0;
		float weaponMax = 0;
		std::string mainStat; // "Strength", "Dexterity" or "Mind"
	};

	// HeroNumbers
	// The numbers on the page of a hero without items, in the client's own notation. It works them out by itself for the
	// heroes a player has, but not for one still to be activated (creatureprofile.html).
	class HeroNumbers {
		public:
			HeroNumbers(HeroBase base, const AbilityScripts& scripts);
			HeroNumbers(const HeroNumbers&) = delete; // The scripts ask this very one
			HeroNumbers& operator=(const HeroNumbers&) = delete;

			// "STR,14,0;...;HLTH,200,70;": what the class gives, and what the main stats add (0x9e2580).
			std::string GetStats() const;

			// "868969257!minDamage,4;...": every number a description can name (0x4ce8c0).
			std::string GetValues(std::span<const uint32_t> abilities) const;

			// "868969257!DMG!minDamage,maxDamage;...": what stands beside each ability's name (0x4cece0).
			std::string GetShown(std::span<const uint32_t> abilities) const;

		private:
			std::optional<std::string> GetValue(uint32_t ability, std::string_view token, bool isBasic) const;
			float GetAttribute(std::string_view name) const;
			float GetScale(const std::string& scalingAttribute, float coefficient) const;

		private:
			HeroBase mBase;
			const AbilityScripts& mScripts;
			AbilityScripts::Hero mHero;
	};
}

#endif
