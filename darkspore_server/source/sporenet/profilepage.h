
#ifndef _SPORENET_PROFILEPAGE_HEADER
#define _SPORENET_PROFILEPAGE_HEADER

// Include
#include <array>
#include <cstdint>
#include <pugixml.hpp>
#include <string>
#include <vector>

// SporeNet
namespace SporeNet {
	// ProfileHero
	struct ProfileHero {
		uint32_t id = 0;
		std::string nameKey; // Table and text, as "0xdf75b8ce!0x0ababafd"
		std::string type;
		std::string heroClass;
		float gearScore = 0;
		float itemPoints = 0;
		std::string largePicture;
		std::string smallPicture;
	};

	// ProfileAbility
	struct ProfileAbility {
		uint32_t id = 0;
		std::string nameKey;
		std::string descriptionKey;
	};

	// ProfileItem
	struct ProfileItem {
		std::string slot; // "offense", "defense", "utility", "weapon", "grasper" or "foot"
		bool isDetail = false;
		std::string stats; // "STR,12,0;DEX,3,0;"
		uint32_t level = 0;
		std::string classTypes;   // With commas between them, or "all"
		std::string scienceTypes;
		uint32_t rarity = 0; // From 0
		uint32_t rigblock = 0;
		uint32_t suffix = 0;
		uint32_t prefix = 0;
		uint32_t secondPrefix = 0;
		std::string picture;
		float weaponFactor = 0;
	};

	// HeroDetails
	struct HeroDetails {
		ProfileHero hero;
		std::string descriptionKey;
		int64_t owner = 0; // The page takes the values of the player's own heroes from the game itself
		std::string stats;
		std::string abilityValues; // The numbers in the abilities' descriptions, and which of them stands beside each name
		std::string abilityShown;
		float weaponMin = 0;
		float weaponMax = 0;
		std::string slots; // "all", "no_hands" or "no_feet"
		std::array<ProfileAbility, 5> abilities; // Basic, the two special ones, the one of its variant, passive
		std::vector<ProfileItem> items;
	};

	// ProfilePage
	// Writes what the game's own profile page reads (playerprofile.html in Data/Web.package). The page stops at the first
	// value it does not find or finds empty, and then shows nothing at all.
	class ProfilePage {
		public:
			static void WriteHeroes(pugi::xml_node& response, const std::vector<ProfileHero>& heroes);
			// The page shows one squad, the one last played.
			static void WriteSquad(pugi::xml_node& response, const std::string& name, const std::vector<ProfileHero>& heroes);

			// The page of one hero (creatureprofile.html).
			static void WriteDetails(pugi::xml_node& response, const HeroDetails& details);

			// Where the game keeps the text of a hero: each has a table named after it, for all of its variants.
			static std::string TextKey(const std::string& heroName, const std::string& text);
	};
}

#endif
