
#ifndef _SPORENET_HEROLIST_HEADER
#define _SPORENET_HEROLIST_HEADER

// Include
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

// SporeNet
namespace SporeNet {
	// One of the game's heroes, as its own files describe it.
	struct HeroKind {
		uint32_t noun = 0;
		std::string name;       // "Blitz Alpha". Saves name a hero by it
		std::string nameTextId; // Of the hero without its variant
		uint32_t element = 0;   // As the scripts' nDamageTypes count: Technology 0 ... Supernatural 4
		uint32_t heroClass = 0; // Sentinel 0, Ravager 1, Tempest 2
	};

	// All heroes in a folder of playerClass files, by name. The game's own test characters are left out.
	std::vector<HeroKind> ReadHeroes(const std::filesystem::path& folder);
}

#endif
