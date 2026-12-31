
#ifndef _SPORENET_ACCOUNTCHANGE_HEADER
#define _SPORENET_ACCOUNTCHANGE_HEADER

// Include
#include "partrarity.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>
#include <pugixml.hpp>

// SporeNet
namespace SporeNet {
	enum class ChangeKind : uint8_t {
		GiveHero,
		TakeHero,
		GiveHeroPick, // The player chooses, as after a level up
		GiveItem,
		TakeItem,
		GiveNamedItem // A unique one that is known by its name
	};

	// AccountChange
	// Something that the host gives to a player or takes from them (docs/hostchanges.md).
	struct AccountChange {
		std::string number; // Of this change. It comes again with the same one if nobody has heard that it is done
		ChangeKind kind = ChangeKind::GiveHeroPick;
		uint32_t what = 0; // A hero's noun, the body part or the name (suffix) of an item to give, or which of the player's items to take
		uint32_t level = 0; // Of an item to give
		PartRarity rarity = PartRarity::Basic;
	};

	enum class ChangeAnswer : uint8_t {
		Done,
		Later,    // In a level it cannot be
		Worn,
		Last,     // Nobody loses their only hero
		NotThere, // The player does not have it, or not any more
		Owned,
		Unknown,  // This server has no such hero or item
		Full
	};

	std::string_view ToString(ChangeAnswer answer);

	// ChangeReceipts
	// Which changes are in a save. They are written with what they changed, so that both are there or neither.
	class ChangeReceipts {
		public:
			bool Has(std::string_view number) const;
			void Add(const std::string& number);

			void Read(const pugi::xml_node& node);
			void Write(pugi::xml_node& node) const;

		private:
			std::vector<std::string> mNumbers; // The oldest first
	};
}

#endif
