
#ifndef _SPORENET_PROFILEPAGE_HEADER
#define _SPORENET_PROFILEPAGE_HEADER

// Include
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

	// ProfilePage
	// Writes what the game's own profile page reads (playerprofile.html in Data/Web.package). The page stops at the first
	// value it does not find or finds empty, and then shows nothing at all.
	class ProfilePage {
		public:
			static void WriteHeroes(pugi::xml_node& response, const std::vector<ProfileHero>& heroes);
			// The page shows one squad, the one last played.
			static void WriteSquad(pugi::xml_node& response, const std::string& name, const std::vector<ProfileHero>& heroes);

			// Where the game keeps the text of a hero: each has a table named after it, for all of its variants.
			static std::string TextKey(const std::string& heroName, const std::string& text);
	};
}

#endif
