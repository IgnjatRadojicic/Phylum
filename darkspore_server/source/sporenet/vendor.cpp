
// Include
#include "vendor.h"
#include "partprice.h"

#include "utils/functions.h"

#include <algorithm>
#include <cmath>
#include <iostream>

// SporeNet
namespace SporeNet {
	std::vector<WeaponOffer> Vendor::ReadOffers(const char* path) {
		std::vector<WeaponOffer> offers;
		pugi::xml_document document;
		if (!document.load_file(path)) {
			std::cout << "The shop has no weapons: cannot read " << path << std::endl;
			return offers;
		}
		for (const auto& entry : document.child("weapontuning").child("weapon").children("entry")) {
			offers.push_back({
				.id = entry.child("refId").text().as_uint(), // In hex
				.rigblock = static_cast<uint16_t>(entry.child("rigblockId").text().as_uint()),
				.suffix = static_cast<uint16_t>(entry.child("suffixId").text().as_uint()),
				.itemLevel = static_cast<uint16_t>(entry.child("itemLevel").text().as_uint()),
				.price = entry.child("cost").text().as_uint(),
				.playerLevel = entry.child("avatarLevel").text().as_uint(),
				.chainProgression = entry.child("chainProgression").text().as_uint()
			});
		}
		return offers;
	}

	std::optional<std::vector<Part>> Vendor::Trade(std::string_view request, Parts& parts, Buyer& buyer) const {
		Parts newParts = parts;
		Buyer newBuyer = buyer;
		const size_t owned = parts.size();

		for (const auto& order : utils::explode_string(request, ';')) {
			if (order.size() < 2) {
				return std::nullopt;
			}
			const auto id = utils::to_number<uint32_t>(order.substr(1));
			if (order.front() == 'p') {
				if (!Buy(id, newParts, newBuyer)) {
					return std::nullopt;
				}
				continue;
			}
			auto* part = newParts.Find(id);
			if (!part && newParts.WasTaken(id)) {
				// The game still shows it, and its editor hangs for good if a sale or buying back is refused (0x4bdb80, seen 2026-12-29).
				// So the answer is yes, and nothing happens.
				continue;
			}
			if (!part) {
				return std::nullopt;
			}
			bool isDone = false;
			switch (order.front()) {
				case 'b': isDone = BuyBack(*part, newParts, newBuyer); break;
				case 's': isDone = Sell(*part, newBuyer); break;
				case 'f': isDone = MakeFlair(*part); break;
			}
			if (!isDone) {
				return std::nullopt;
			}
		}

		parts = std::move(newParts);
		buyer = newBuyer;
		return std::vector<Part>(parts.begin() + owned, parts.end());
	}

	bool Vendor::Buy(uint32_t offerId, Parts& parts, Buyer& buyer) const {
		const auto offer = std::ranges::find(mOffers, offerId, &WeaponOffer::id);
		if (offer == mOffers.end() || buyer.level < offer->playerLevel || buyer.chainProgression < offer->chainProgression
			|| buyer.dna < offer->price || !HasRoom(parts, buyer)) {
			return false;
		}
		buyer.dna -= offer->price;

		Part part(offer->rigblock);
		part.SetSuffix(offer->suffix);
		part.SetLevel(offer->itemLevel);
		part.SetRarity(PartRarity::Uncommon);
		part.SetCost(PriceOfLevel(offer->itemLevel));
		part.SetCreationDate(utils::get_unix_time());
		parts.AddPart(std::move(part));
		return true;
	}

	bool Vendor::BuyBack(Part& part, const Parts& parts, Buyer& buyer) {
		const auto price = SalePrice(part);
		// The client asks for more than the price here, not for as much.
		if (part.GetMarketStatus() != MarketStatus::Sold || buyer.dna <= price || !HasRoom(parts, buyer)) {
			return false;
		}
		buyer.dna -= price;
		part.SetMarketStatus(MarketStatus::Owned);
		return true;
	}

	bool Vendor::Sell(Part& part, Buyer& buyer) {
		if (part.GetMarketStatus() != MarketStatus::Owned || part.GetEquippedToCreatureId() != 0) {
			return false;
		}
		buyer.dna += SalePrice(part);
		part.SetMarketStatus(MarketStatus::Sold);
		return true;
	}

	void Vendor::SellIfNoRoom(Part& part, const Parts& parts, Buyer& buyer) {
		if (!HasRoom(parts, buyer)) {
			Sell(part, buyer);
		}
	}

	bool Vendor::MakeFlair(Part& part) {
		if (part.IsFlair() || part.GetMarketStatus() != MarketStatus::Owned) {
			return false;
		}
		part.SetIsFlair(true);
		return true;
	}

	uint32_t Vendor::SalePrice(const Part& part) {
		constexpr uint32_t flairPrice = 5;
		return part.IsFlair() ? flairPrice : static_cast<uint32_t>(std::nearbyint(static_cast<float>(PriceOfLevel(part.GetLevel())) * 0.5f));
	}

	bool Vendor::HasRoom(const Parts& parts, const Buyer& buyer) {
		return static_cast<uint32_t>(std::ranges::count_if(parts, &Part::TakesRoom)) < buyer.inventorySize;
	}
}
