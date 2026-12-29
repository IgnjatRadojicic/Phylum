
#ifndef _SPORENET_VENDOR_HEADER
#define _SPORENET_VENDOR_HEADER

// Include
#include "part.h"

#include <optional>
#include <string_view>
#include <vector>

// SporeNet
namespace SporeNet {
	// WeaponOffer
	// A weapon the ship's shop always sells, from the game's WeaponTuning.
	struct WeaponOffer {
		uint32_t id = 0;
		uint16_t rigblock = 0;
		uint16_t suffix = 0;
		uint16_t itemLevel = 0;
		uint32_t price = 0;
		uint32_t playerLevel = 0;      // The least that may buy it
		uint32_t chainProgression = 0; // The same
	};

	// Buyer
	// What the shop needs to know of a player.
	struct Buyer {
		uint32_t dna = 0;
		uint32_t level = 0;
		uint32_t chainProgression = 0;
		uint32_t inventorySize = 0;
	};

	// Vendor
	// The ship's shop. The client's rules are at 0x435820 (docs/items.md).
	class Vendor {
		public:
			explicit Vendor(std::vector<WeaponOffer> offers) : mOffers(std::move(offers)) {}

			static std::vector<WeaponOffer> ReadOffers(const char* path);

			// Does everything a request asks ("p12;s7": buy offer 12, sell item 7) or, if anything in it is not
			// allowed, nothing. Returns the items bought.
			std::optional<std::vector<Part>> Trade(std::string_view request, Parts& parts, Buyer& buyer) const;

			// An item that comes in while the bag is full is sold at once, and can be bought back
			// (the game's text 0x0b874922).
			static void SellIfNoRoom(Part& part, const Parts& parts, Buyer& buyer);

			static bool HasRoom(const Parts& parts, const Buyer& buyer);

		private:
			bool Buy(uint32_t offerId, Parts& parts, Buyer& buyer) const;
			static bool BuyBack(Part& part, const Parts& parts, Buyer& buyer);
			static bool Sell(Part& part, Buyer& buyer);
			static bool MakeFlair(Part& part);

			static uint32_t SalePrice(const Part& part);

		private:
			std::vector<WeaponOffer> mOffers;
	};
}

#endif
